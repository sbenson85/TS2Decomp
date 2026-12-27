// Differential tests for how nTSCASCore::cTSSimOutfitData finds the skins of what a Sim wears and puts them on its model:
// CollectWornKeys 0xb99440, CollectDefaultKeys 0xb98d50, GetSkinToneSkin 0xb98830, GetMannequinTexture 0xb990b0, KeepSkin
// 0xba6630 (with the order it drops kept skins in, 0xba9f60), ReuseKeptSkin 0xba7cb0, PutOnKeptSkin 0xba7b80, WearPetSkins
// 0xba9910, WearHumanSkins 0xba7d90; and the free function BuildLayeredMaterial 0xbab1e0 (the world:
// tests/cas_sim_outfit_data_fixture.h).
//
// Services, resources, nodes and shapes are fakes, the skin extensions our real ones (both sides call them through their
// vtables). Callees with tests of their own are stood in for on both sides; slots 96 (WearHumanSkins) and 101 (CollectWornKeys) of
// the outfit are recorded.
//
// Narrowed:
// - How often fakes are counted up and down while held, and how often an unchanging property is asked for, is not compared,
//   only what is left of the counts at the end (e.g. WearHumanSkins releases at 0xba7eb2, 0xba7ece; GetMannequinTexture
//   0xb990b0 getters at 0xb990d7, 0xb990fa, 0xb99114 and releases at 0xb9926a, 0xb993a2).
// - KeepSkin, PutOnKeptSkin: the time is the C runtime's clock(), the image's own (0x1ba00b) or ours: the original's is a
//   stand-in's answer, ours is checked to lie between the clock before and after the call.
// - CollectDefaultKeys: a skin the catalog finds always has its entry, used unchecked (0xb98e02, 0xb98e4f).
// - WearHumanSkins, WearPetSkins: every shape of a skin has its mesh, whose subsets are asked for unchecked (0xba819b,
//   0xba9c19).
// - WearHumanSkins: a default skin the catalog finds always has its entry, used unchecked (0xba8bac-0xba8bb3).
// - WearHumanSkins: the scene graph's service is there, used unchecked (0xba8671); a material that is to be compared with
//   the types put on hair and babies has a type (0xba9439 and 0xba94e8 pass it to a string compare).
// - The bool results are compared by al and the bool arguments are bytes, the parts the originals set and read (0xb997ff,
//   0xb9945b; 0xb98df8, 0xb98f86, 0xb98d6b; 0xb9894b; 0xba7d24, 0xba7d30).
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "cas/OutfitHelpers.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "gz/cIGZString.h"
#include "sg/CompositedTextureFactories.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"
#include "sg/cSkinExtension.h"
#include "sg/cTextureManager.h"

#include <algorithm>
#include <ctime>

namespace {

using namespace outfitfx;
using namespace nGZSceneGraph;
using nTSCASCore::SkinPtrVector;
using Fake = svcfx::Obj;

constexpr uint32_t kPersistCell = 0x10fc6bc, kCatalogCell = 0x10fc6c0, kFrameworkCell = 0x10c9378, kMaterialManagerCell = 0x10f8fcc;

constexpr uint32_t kFlags[] = {0, 1, 0x100, 1}; // bools with the bytes above them left over

uint32_t Norm(const void *p) { return svcfx::Norm(Word(p)); }

// The fakes of all the tests here.
constexpr unsigned kPersist = 0, kCatalog = 1, kModel = 2, kResource = 3, kOverlay = 4;
constexpr unsigned kSkins = 5, kSkinCount = 3;
constexpr unsigned kEntries = 8;                           // of the skins; and, in the tests that need none of those, the
constexpr unsigned kOverrides = 8, kOverrideCount = 3;     // materials the skins give their subsets
constexpr unsigned kMaterials = 11, kMaterialCount = 3;    // material definitions
constexpr unsigned kCopy = 14;                             // what a material's Clone answers
constexpr unsigned kShapes = 15, kShapeCount = 2, kMesh = 17, kIterators = 18;
constexpr unsigned kManager = 21;                          // the scene graph system and its material manager
constexpr unsigned kSceneResource = 22, kPersistResource = 23;

// FindType1 (slot 11) takes nine words, more than the fakes' generic slots. The masks and the category are bytes and a word.
void __fastcall FindType1(Fake *, void *, SkinPtrVector *out, uint32_t ages, uint32_t genders, const Key *skinTone,
                          const Key *hairTone, uint32_t species, uint32_t parts, uint32_t category, const Key *creator)
{
    Ev(0xf17d);
    for (uint32_t word : {uint32_t(out->size()), ages & 0xff, genders & 0xff, species & 0xff, parts, category & 0xffff}) Ev(word);
    for (const Key *key : {skinTone, hairTone, creator}) LogKey(key);
    if (OneIn(2)) return;
    for (uint32_t n = 1 + gRng() % 3; n != 0; --n) out->push_back(&F(kSkins + gRng() % kSkinCount));
}

uint32_t gMissing; // one resource in so many is missing
// GetResource(key, iid, out, 0, 0) for whatever is asked of it.
uint32_t GiveResource(Fake *, uint32_t *args)
{
    LogKey(Pointer<const Key>(args[0]));
    Ev(*Pointer<uint32_t>(args[2]));
    if (OneIn(gMissing)) return Al(false);
    unsigned fake = kResource;
    if (args[1] == nTSCASCore::cITSSkinEntry::kInterfaceId) {
        fake = kSkins + gRng() % kSkinCount;
    } else if (args[1] == cIMaterialDefinition::kIid) {
        fake = kMaterials + gRng() % kMaterialCount;
    } else if (args[1] == nTSCASCore::cITSMeshOverlayEntry::kInterfaceId) {
        if (!OneIn(6)) return Al(false);
        fake = kOverlay;
    }
    return GiveFake(args[2], fake), Al(true);
}

uint32_t gOverridden; // one skin in so many has no materials of its own
uint32_t GiveOverrides(Fake *, uint32_t *args)
{
    auto &materials = *Pointer<nTSCASCore::MaterialOverrideList>(args[0]);
    Ev(uint32_t(materials.size()));
    if (OneIn(gOverridden)) return 0;
    for (uint32_t n = 1 + gRng() % 3; n != 0; --n)
        materials.push_back(reinterpret_cast<nTSCASCore::cITSSkinMaterialOverride *>(&F(kOverrides + gRng() % kOverrideCount)));
    return 0;
}

} // namespace

// ---- which skins ----

namespace {

uint32_t __fastcall StandCollectDefault(Outfit *self, void *, uint32_t category, uint32_t part, ResourceKeyVector *keys, uint32_t append)
{
    Ev(0x8d50);
    for (uint32_t word : {self->id, category, part, append & 0xff}) Ev(word);
    LogKeys(*keys);
    for (uint32_t n = gRng() % 3; n != 0; --n) keys->push_back(RandomKey(gRng));
    return Al(!OneIn(3));
}

} // namespace

DIFF_TEST(cTSSimOutfitData_CollectWornKeys, 0xb99440)
{
    shape::StandIn collectDefault{0xb98d50, &Obj::CollectDefaultKeys, &StandCollectDefault};
    using Fn = bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, ResourceKeyVector *, bool *);
    Check<Fn>(ctx, "CollectWornKeys", 0xb99440, Body(&Obj::CollectWornKeys), 8000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        Outfit outfit(1, rng);
        if (rng() % 2) outfit->mSpecies = 1;
        const uint32_t bit = rng() % 14, part = 1u << bit;
        const uint32_t category = rng() % 4 ? 1u << rng() % 13 : 0x400;
        const uint32_t value = rng() % 2 ? 0 : 1u << rng() % 13;
        outfit->mPartValues[bit] = value;
        outfit->mPartFlags = rng();
        for (uint32_t which : {category, value, 1u, 0x400u})
            for (auto *lists : {&outfit->mPartKeys, &outfit->mOverridePartKeys})
                if (rng() % 3 == 0) (*lists)[OutfitPartMapKey(part, which)] = RandomKeys(rng, 3);
        outfit.Record(101, "v", 0, [](Outfit &, const uint32_t *) -> uint32_t { return Al(!OneIn(4)); }); // ArePartsAvailable
        ResourceKeyVector out = RandomKeys(rng, 2);
        bool overridden = rng() % 2 != 0;
        Ev(call(outfit, category, part, kFlags[rng() % 4], &out, &overridden));
        LogKeys(out);
        Ev(overridden);
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_CollectDefaultKeys, 0xb98d50)
{
    svcfx::Globals globals;
    globals.Set(kCatalogCell, &F(kCatalog));
    using Fn = bool(__thiscall *)(void *, uint32_t, uint32_t, ResourceKeyVector *, uint32_t);
    Check<Fn>(ctx, "CollectDefaultKeys", 0xb98d50, Body(&Obj::CollectDefaultKeys), 6000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        F(kCatalog).table[11] = reinterpret_cast<void *>(&FindType1);
        for (unsigned i = 0; i < kSkinCount; ++i) {
            Answer<3>(kSkins + i, &F(kEntries + i));
            AnswerKey<3>(kEntries + i, SomeKey(20 + i));
            Answer<25>(kEntries + i, rng() % 4 ? rng() & ~4u : rng()); // the flags
        }
        Outfit outfit(1, rng);
        if (rng() % 2) outfit->mSpecies = 1;
        if (rng() % 2) outfit->mAges = 0x10;
        if (rng() % 2) outfit->mHairTone = Key{std::array<uint32_t, 3>{1, 5, 6}[rng() % 3], 0, 0, 0};
        ResourceKeyVector out = RandomKeys(rng, 2);
        Ev(call(outfit, 1u << rng() % 13, rng() % 3 ? 1u << rng() % 14 : 1, &out, kFlags[rng() % 4]));
        LogKeys(out);
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_GetSkinToneSkin, 0xb98830)
{
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    using Fn = bool(__thiscall *)(void *, uint32_t, uint32_t, void **);
    Check<Fn>(ctx, "GetSkinToneSkin", 0xb98830, Body(&Obj::GetSkinToneSkin), 2000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        gMissing = 4;
        F(kPersist).Set(5, "xdxdd", 0, &GiveResource);
        Outfit outfit(1, rng);
        for (uint32_t part = 1; part <= 0x20; part <<= 1)
            if (rng() % 2) outfit->mPartKeys[OutfitPartMapKey(part, 0x80)] = {SomeKey(1 + rng() % 7), SomeKey(1 + rng() % 7)};
        void *skin = nullptr;
        Ev(call(outfit, 1u << rng() % 6, nTSCASCore::cITSSkinEntry::kInterfaceId, &skin));
        Ev(Norm(skin));
        LogRefs();
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_GetMannequinTexture, 0xb990b0)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    globals.Set(kCatalogCell, &F(kCatalog));
    using Fn = const char *(__thiscall *)(void *);
    Check<Fn>(ctx, "GetMannequinTexture", 0xb990b0, Body(&Obj::GetMannequinTexture), 3000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        gMissing = 4;
        gOverridden = 5;
        Answer<3>(kPersist, &F(kManager));
        F(kPersist).Set(5, "xdxdd", 0, &GiveResource);
        F(kCatalog).table[11] = reinterpret_cast<void *>(&FindType1);
        for (unsigned i = 0; i < kSkinCount; ++i) F(kSkins + i).Set(12, "x", 0, &GiveOverrides);
        for (unsigned i = 0; i < kOverrideCount; ++i) AnswerKey<5>(kOverrides + i, SomeKey(1 + i));
        static const char *const kTextures[] = {nullptr, nullptr, "a-texture", "another texture that is quite long", ""};
        for (unsigned i = 0; i < kMaterialCount; ++i) {
            F(kMaterials + i).value[0] = Word(kTextures[rng() % 5]);
            F(kMaterials + i).Set(23, "x", 0, [](Fake *self, uint32_t *args) -> uint32_t { // FindProperty
                return LogText(Pointer<const char>(args[0])), self->value[0];
            });
        }
        Outfit outfit(1, rng);
        for (uint32_t n = rng() % 4; n != 0; --n) {
            const uint32_t ages = 1u << rng() % 6, species = std::array<uint32_t, 4>{1, 2, 4, 8}[rng() % 4];
            outfit->mMannequinTextures[ages << 16 | (1 + rng() % 3) << 8 | species] = "one known before";
        }
        if (rng() % 2) outfit->mGenders |= rng() << 8, outfit->mAges |= rng() << 8; // only the low bytes tell Sims apart
        LogText(call(outfit)); // asked twice: the second answer may be a remembered one
        LogText(call(outfit));
        LogRefs();
        outfit.Capture();
    });
}

// ---- the skins kept ----

namespace {

// Kept skins with random times (most far apart, from long ago), of the keys SomeKey(first) on.
void FillKept(Outfit &outfit, Rng &rng, uint32_t first, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) {
        const Key key = SomeKey(first + i);
        nTSCASCore::KeptSkin &kept = outfit->mKeptSkins[{key.type, key.group, key.instance, key.resource}];
        kept.mModel = rng() % 4 ? &F(kModel) : rng() % 2 ? &F(kResource) : nullptr;
        kept.mSkin = gSkins[rng() % gSkins.size()];
        kept.mTakenOffAt = 0x40000000 + (rng() % 3 ? rng() : rng() % 4 + 0x7ffffffe);
    }
}

} // namespace

DIFF_TEST(cTSSimOutfitData_KeepSkin, 0xba6630)
{
    shape::CodePatch clockStand{0x1ba00b, reinterpret_cast<const void *>(&StandClock)};
    using Fn = void(__thiscall *)(void *, void *, const Key *);
    Check<Fn>(ctx, "KeepSkin", 0xba6630, Body(&Obj::KeepSkin), 3000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        MakeSkins(3);
        Outfit outfit(1, rng);
        outfit->mKeptSkinsModel = rng() % 8 ? reinterpret_cast<cIGZUnknown *>(&F(kModel)) : nullptr;
        FillKept(outfit, rng, 1, rng() % 4 ? 8 + rng() % 5 : rng() % 13);
        const Key key = SomeKey(1 + rng() % 16);
        const uint32_t before = std::clock();
        call(outfit, gSkins[rng() % 3].Get(), &key);
        LogKeptSkins(outfit->mKeptSkins, call.original, before, std::clock());
        outfit->mKeptSkins.clear();
        DropSkins();
        outfit.Capture();
    });
}

namespace {

void __stdcall StandPutOnKept(cICompositionTreeNode *model, nTSCASCore::KeptSkin *kept)
{
    Ev(0x7b80);
    Ev(Norm(model));
    Ev(SkinIndex(kept->mSkin.Get()));
    Ev(kept->mTakenOffAt);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_ReuseKeptSkin, 0xba7cb0)
{
    shape::StandIn putOn{0xba7b80, &Obj::PutOnKeptSkin, &StandPutOnKept};
    using Fn = bool(__thiscall *)(void *, void *, const Key *);
    Check<Fn>(ctx, "ReuseKeptSkin", 0xba7cb0, Body(&Obj::ReuseKeptSkin), 2000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        MakeSkins(3);
        Outfit outfit(1, rng);
        outfit->mKeptSkinsModel = rng() % 8 ? reinterpret_cast<cIGZUnknown *>(&F(kModel)) : nullptr;
        FillKept(outfit, rng, 1, rng() % 8);
        const Key key = SomeKey(1 + rng() % 8);
        Ev(call(outfit, &F(kModel + 10), &key));
        outfit->mKeptSkins.clear();
        DropSkins();
        outfit.Capture();
    });
}

namespace {

// AddExtension (slot 22) on a node: a real skin or a fake.
uint32_t LogExtension(Fake *, uint32_t *args)
{
    for (uint32_t i = 0; i < gSkins.size(); ++i)
        if (static_cast<cIExtension *>(gSkins[i].Get()) == Pointer<cIExtension>(args[0])) return Ev(i), 0;
    return Ev(svcfx::Norm(args[0])), 0;
}

} // namespace

DIFF_TEST(cTSSimOutfitData_PutOnKeptSkin, 0xba7b80)
{
    static constexpr unsigned kOwners = 3, kOwnerCount = 2, kPairShapes = 5, kPairShapeCount = 4, kExtensions = 9, kExtensionCount = 4;
    shape::CodePatch clockStand{0x1ba00b, reinterpret_cast<const void *>(&StandClock)};
    CheckFunction(ctx, "PutOnKeptSkin", 0xba7b80, &Obj::PutOnKeptSkin, 2000, [](Rng &rng, auto putOn, bool original) {
        gRng.seed(rng());
        QuietRefs();
        MakeSkins(1);
        for (unsigned node : {kModel, kOwners, kOwners + 1}) F(node).Set(22, "x", 0, &LogExtension);
        ShapeNode shapes[2];
        for (ShapeNode &node : shapes)
            for (unsigned i = 0; i < kPairShapeCount; ++i) node.hasShape[kPairShapes + i] = rng() % 2 != 0;
        cISkinExtension *const skin = gSkins[0].Get();
        if (rng() % 4 == 0) skin->SetOwner(reinterpret_cast<cIObjectGraphNode *>(&F(kOwners)));
        for (uint32_t n = rng() % 5; n != 0; --n)
            skin->AddPair(shapes[rng() % 2].Get(), reinterpret_cast<cIGZUnknown *>(&F(kPairShapes + rng() % kPairShapeCount)));

        nTSCASCore::KeptSkin kept;
        kept.mModel = &F(kOwners + 1);
        kept.mSkin = gSkins[0];
        kept.mTakenOffAt = 0x7fffffff;
        for (uint32_t n = rng() % 4; n != 0; --n) {
            auto *const extension = reinterpret_cast<cIExtension *>(&F(kExtensions + rng() % kExtensionCount));
            kept.mExtensions.push_back({reinterpret_cast<cIObjectGraphNode *>(&F(kOwners + rng() % kOwnerCount)),
                                        cRZAutoRefCount<cIExtension>(extension)});
        }
        const uint32_t before = std::clock();
        putOn(reinterpret_cast<cICompositionTreeNode *>(&F(kModel)), &kept);
        const uint32_t after = std::clock();
        const bool now = original ? kept.mTakenOffAt == kImageClock : kept.mTakenOffAt >= before && kept.mTakenOffAt <= after;
        Ev(now ? 0x0c10c4 : kept.mTakenOffAt);
        Ev(Norm(kept.mModel));
        Ev(SkinIndex(kept.mSkin.Get()));
        for (const auto &entry : kept.mExtensions) Ev(Norm(entry.mOwner)), Ev(Norm(entry.mExtension.Get()));
        kept.mExtensions.clear();
        kept.mSkin = nullptr;
        skin->SetOwner(nullptr);
        DropSkins();
        LogRefs();
        Ev(shapes[0].refs), Ev(shapes[1].refs);
    });
}

// ---- putting them on ----

namespace {

uint32_t __cdecl StandBuildComposite(const std::vector<cIGZString *> *names, const std::vector<cIGZString *> *masks,
                                     const std::vector<uint32_t> *amounts, cIGZString *out, uint32_t reloadExisting,
                                     uint32_t forceComposite, uint32_t hair, uint32_t rgba, const char *templateMaterial)
{
    Ev(0xb290);
    for (const auto *list : {names, masks}) {
        Ev(uint32_t(list->size()));
        for (const cIGZString *text : *list) LogText(text ? text->ToChar() : nullptr);
    }
    Ev(uint32_t(amounts->size()));
    for (uint32_t amount : *amounts) Ev(amount);
    LogText(out->ToChar());
    for (uint32_t word : {reloadExisting, forceComposite, hair, rgba}) Ev(word & 0xff);
    LogText(templateMaterial);
    return gRng();
}

} // namespace

DIFF_TEST(cTSSimOutfitData_BuildLayeredMaterial, 0xbab1e0)
{
    shape::StandIn build{0xbab290, &nTSSG::BuildCompositeMaterialTextures, &StandBuildComposite};
    CheckFunction(ctx, "BuildLayeredMaterial", 0xbab1e0, &nTSCASCore::BuildLayeredMaterial, 500, [](Rng &rng, auto layered, bool) {
        gRng.seed(rng());
        std::vector<cRZString> texts;
        for (uint32_t n = rng() % 6; n != 0; --n) texts.emplace_back(RandomText(rng).c_str());
        std::vector<cIGZString *> names, masks;
        for (cRZString &text : texts) {
            names.push_back(text.AsInterface());
            masks.push_back(rng() % 2 ? text.AsInterface() : nullptr);
        }
        cRZString out("what is there");
        Ev(layered(&names, &masks, out.AsInterface(), uint8_t(rng() % 2), uint8_t(rng() % 2), uint8_t(rng() % 2), uint8_t(rng() % 2),
                   rng() % 2 ? "a template" : nullptr));
    });
}

namespace {

uint32_t __fastcall StandReuse(Outfit *self, void *, void *model, const Key *key)
{
    Ev(0x7cb0), Ev(self->id), Ev(Norm(model)), LogKey(key);
    return Al(OneIn(6));
}
void __fastcall StandKeep(Outfit *self, void *, cISkinExtension *skin, const Key *key)
{
    Ev(0x6630), Ev(self->id), Ev(SkinIndex(skin)), LogKey(key);
}
const char *__fastcall StandMannequin(Outfit *, void *) { return "the mannequin's"; } // the same however often it is asked
cISkinExtension *__cdecl StandFindSkin(cIObjectGraphNode *node, const char *name, cISkinExtension *after)
{
    Ev(0xa100), Ev(Norm(node)), LogText(name), Ev(SkinIndex(after));
    return OneIn(3) ? gSkins[gRng() % gSkins.size()].Get() : nullptr;
}
cISkinExtension *__cdecl StandLoadModel(cICompositionTreeNode *node, const char *name, cIResourceNode *resource, uint32_t word,
                                        int32_t filter)
{
    Ev(0x8a20), Ev(Norm(node)), LogText(name), Ev(Norm(resource)), Ev(word), Ev(uint32_t(filter));
    return OneIn(6) ? nullptr : gSkins[gRng() % gSkins.size()].Get();
}
void __cdecl StandRebind(cISkinExtension *skin, const char *material, const char *subset)
{
    Ev(0xa1f0), Ev(SkinIndex(skin)), LogText(material), LogText(subset);
}
uint32_t __cdecl StandBuildTextures(const char *material, const char *defaultTexture)
{
    return Ev(0xd8f0), LogText(material), LogText(defaultTexture), Al(OneIn(2));
}

// The stand-ins both WearPetSkins and WearHumanSkins need.
struct WearStandIns {
    shape::StandIn reuse{0xba7cb0, &Obj::ReuseKeptSkin, &StandReuse};
    shape::StandIn keep{0xba6630, &Obj::KeepSkin, &StandKeep};
    shape::StandIn mannequin{0xb990b0, &Obj::GetMannequinTexture, &StandMannequin};
    shape::StandIn findSkin{0xaea100, &FindSkinExtensionByName, &StandFindSkin};
    shape::StandIn loadModel{0xae8a20, &LoadObjectModel, &StandLoadModel};
    shape::StandIn rebind{0xaea1f0, &RebindSkin, &StandRebind};
    shape::StandIn buildTextures{0xbad8f0, &nTSSG::BuildMaterialCompositeTextures, &StandBuildTextures};
};

// The framework's GetSystemService: the scene graph system, which is its own material manager here. The skin extensions ask
// for the event system besides, which there is none of.
uint32_t __fastcall GetService(Fake *, void *, uint32_t service, uint32_t iid, void **out)
{
    if (service != 0xe5074b6b) return 0;
    Ev(iid), Ev(Word(*out));
    return GiveFake(Word(out), kManager), Al(true);
}

struct WearCells {
    svcfx::Globals globals;
    WearCells()
    {
        globals.Set(kPersistCell, &F(kPersist));
        globals.Set(svcfx::kPersistCell, &F(kPersist));
        globals.Set(kCatalogCell, &F(kCatalog));
        globals.Set(kFrameworkCell, &F(kCatalog));
        globals.Set(kMaterialManagerCell, &F(kManager));
        svcfx::gFrameworkIndex = kCatalog;
    }
};

// The skins, what they are made of and what each has under it; real skin extensions with shapes for the model.
void BuildWardrobe(Rng &rng, ShapeNode &node, uint32_t flags)
{
    gRng.seed(rng());
    QuietRefs();
    gMissing = rng() % 2 ? 6 : 1000;
    gOverridden = std::array<uint32_t, 3>{1, 2, 6}[rng() % 3];
    F(kCatalog).table[5] = reinterpret_cast<void *>(&GetService);
    Answer<5>(kManager, &F(kManager));
    *GameAddress<uint32_t>(kMaterialManagerCell) = rng() % 4 ? Word(&F(kManager)) : 0; // else asked for, and kept there
    Answer<3>(kPersist, &F(kManager));
    F(kPersist).Set(5, "xdxdd", 0, &GiveResource);
    Answer<64>(kResource, rng());
    F(kResource).value[0] = 0;
    for (unsigned i = 0; i < kSkinCount; ++i) {
        const uint32_t categories[] = {0, flags & 0xffff, flags & 0xffff, rng() & 0xffff};
        Answer<7>(kSkins + i, categories[rng() % 4]);
        AnswerKey<10>(kSkins + i, SomeKey(rng() % 8));
        F(kSkins + i).Set(12, "x", 0, &GiveOverrides);
    }
    static const char *const kSubsets[] = {"top", "bottom", "body", "face", "TOP", "Bottom", "a subset with a longer name"};
    for (unsigned i = 0; i < kOverrideCount; ++i) {
        Answer<4>(kOverrides + i, kSubsets[rng() % 7]);
        AnswerKey<5>(kOverrides + i, SomeKey(1 + rng() % 7));
    }

    MakeSkins(3);
    for (unsigned i = 0; i < kShapeCount; ++i) {
        Answer<49>(kShapes + i, &F(kMesh));
        F(kShapes + i).Set(53, "x", 0, [](Fake *self, uint32_t *args) -> uint32_t {
            return LogText(Pointer<const char>(args[0])), Word(self->id % 2 ? "one material" : "another");
        });
    }
    std::vector<const char *> names;
    for (uint32_t n = rng() % 3; n != 0; --n) names.push_back(kSubsets[rng() % 7]);
    SetSubsets(kMesh, kIterators, std::move(names));
    for (auto &skin : gSkins)
        for (uint32_t n = rng() % 3; n != 0; --n)
            skin->AddPair(node.Get(), reinterpret_cast<cIGZUnknown *>(&F(kShapes + rng() % kShapeCount)));
}

} // namespace

DIFF_TEST(cTSSimOutfitData_WearPetSkins, 0xba9910)
{
    WearCells cells;
    WearStandIns standIns;
    using Fn = uint32_t(__thiscall *)(void *, ResourceKeyVector *, void *, uint32_t, uint32_t, uint32_t);
    Check<Fn>(ctx, "WearPetSkins", 0xba9910, Body(&Obj::WearPetSkins), 4000, [](Rng &rng, auto call) {
        const uint32_t flags = 1u << rng() % 13;
        ShapeNode node;
        BuildWardrobe(rng, node, flags);
        Outfit outfit(1, rng);
        ResourceKeyVector keys = RandomKeys(rng, 4);
        Ev(call(outfit, &keys, &F(kModel), flags, 1u << rng() % 14, kFlags[rng() % 4]));
        LogKeys(keys);
        Ev(svcfx::Norm(*GameAddress<uint32_t>(kMaterialManagerCell)));
        DropSkins();
        LogRefs();
        Ev(node.refs);
        outfit.Capture();
    });
}

namespace {

uint32_t __fastcall StandSkinToneSkin(Outfit *self, void *, uint32_t part, uint32_t iid, void **out)
{
    Ev(0x8830), Ev(self->id), Ev(part), Ev(iid), Ev(Word(*out));
    if (OneIn(2)) return Al(false);
    GiveFake(Word(out), kSkins + gRng() % kSkinCount);
    return Al(true);
}
uint32_t __cdecl StandBuildLayered(const std::vector<cIGZString *> *names, const std::vector<cIGZString *> *masks, cIGZString *out,
                                   uint32_t reloadExisting, uint32_t forceComposite, uint32_t hair, uint32_t rgba,
                                   const char *templateMaterial)
{
    Ev(0xb1e0);
    for (const auto *list : {names, masks}) {
        Ev(uint32_t(list->size()));
        for (const cIGZString *text : *list) LogText(text ? text->ToChar() : nullptr);
    }
    LogText(out->ToChar());
    for (uint32_t word : {reloadExisting, forceComposite, hair, rgba}) Ev(word & 0xff);
    LogText(templateMaterial);
    if (!OneIn(6)) out->FromChar(OneIn(2) ? "layers" : "layers whose names need a block");
    return gRng() % 100;
}
uint32_t __cdecl StandResolveName(cIGZString *out, const char *text, uint32_t group, const char *groupName)
{
    Ev(0x7340), LogText(out->ToChar()), LogText(text), Ev(group), LogText(groupName);
    out->FromChar("a name with its group resolved");
    return Al(true);
}

// The material definitions and their manager.
void SetMaterials(Rng &rng, bool needType)
{
    static const char *const kNames[] = {"skin", "shirt", "a material whose name needs a block"};
    static const char *const kTypes[] = {"SimSkin", "simskin", "SimHair", "StandardMaterial", "SimStandardMaterial", "", nullptr};
    for (unsigned i = 0; i < kMaterialCount; ++i) {
        Answer<19>(kMaterials + i, kNames[i]);
        Answer<20>(kMaterials + i, kTypes[rng() % (needType ? 6 : 7)]);
        F(kMaterials + i).Set(7, "", &F(kCopy));
        Answer<8>(kMaterials + i, &F(kSceneResource));
    }
    F(kCopy).Set(12, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { return LogText(Pointer<const char>(args[0])), 0; });
    Answer<9>(kCopy, &F(kSceneResource));
    Answer<7>(kSceneResource, &F(kPersistResource));
    Answer<8>(kSceneResource, &F(kPersistResource));
    F(kPersistResource).Set(3, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
        *Pointer<Key>(args[0]) = RandomKey(gRng);
        return args[0];
    });
    F(kPersistResource).Set(4, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { return LogKey(Pointer<const Key>(args[0])), 1; });

    F(kManager).Set(20, "d");
    F(kManager).Set(21, "d");
    F(kManager).Set(23, "pd", 0, [](Fake *self, uint32_t *) -> uint32_t { return Ev(uint32_t(self->refs)), gRng() % 100; });
    F(kManager).Set(33, "xd", 0, [](Fake *self, uint32_t *args) -> uint32_t {
        Ev(uint32_t(self->refs)); // the scene graph's service is held while its material manager is used
        *Pointer<MaterialInfo>(args[0]) = {"", OneIn(5) ? nullptr : &F(kMaterials + gRng() % kMaterialCount), nullptr, 1, 0};
        return args[0];
    });
}

} // namespace

DIFF_TEST(cTSSimOutfitData_WearHumanSkins, 0xba7d90)
{
    WearCells cells;
    WearStandIns standIns;
    shape::StandIn skinToneSkin{0xb98830, &Obj::GetSkinToneSkin, &StandSkinToneSkin};
    shape::StandIn buildLayered{0xbab1e0, &nTSCASCore::BuildLayeredMaterial, &StandBuildLayered};
    shape::StandIn resolveName{0xae7340, &ResolveResourceName, &StandResolveName};
    using Fn = uint32_t(__thiscall *)(void *, ResourceKeyVector *, void *, uint32_t, uint32_t, uint32_t);
    Check<Fn>(ctx, "WearHumanSkins", 0xba7d90, Body(&Obj::WearHumanSkins), 12000, [](Rng &rng, auto call) {
        const uint32_t flags = rng() % 3 ? 1u << rng() % 13 : 0x80, part = 1u << rng() % 6;
        ShapeNode node;
        BuildWardrobe(rng, node, flags);
        SetMaterials(rng, part <= 2);
        F(kCatalog).table[11] = reinterpret_cast<void *>(&FindType1);
        for (unsigned i = 0; i < kSkinCount; ++i) Answer<3>(kSkins + i, &F(kPersistResource)); // its key: slot 3
        Outfit outfit(1, rng);
        for (uint32_t which : {1u, 2u, 4u, 8u, 0x10u, 0x20u})
            if (rng() % 3) outfit->mPartKeys[OutfitPartMapKey(which, 0x800)] = RandomKeys(rng, 2);
        outfit.Record(96, ""); // SelectSkinToneParts
        ResourceKeyVector keys = RandomKeys(rng, 4);
        Ev(call(outfit, &keys, &F(kModel), flags, part, kFlags[rng() % 4]));
        LogKeys(keys);
        Ev(svcfx::Norm(*GameAddress<uint32_t>(kMaterialManagerCell)));
        DropSkins();
        LogRefs();
        Ev(node.refs);
        outfit.Capture();
    });
}
