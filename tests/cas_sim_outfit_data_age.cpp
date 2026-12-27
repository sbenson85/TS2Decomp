// Differential tests for nTSCASCore::cTSSimOutfitData making a Sim another age: MakeForAge 0xb9ac90, FindMatchingHair
// 0xb982a0, PickRandomHair 0xb98960; the free function AddKeyToParts 0xb931c0; and the filter FindMatchingHair makes,
// cMatchHairColorFilter (Accept 0xb93420), through its interface (the world: tests/cas_sim_outfit_data_fixture.h).
//
// Services, segments, models and materials are fakes. The skins MakeForAge finds are our real entries, those it makes the
// image's on one side and ours on the other: their values are compared, through their interfaces, when they are stored.
// Callees with tests of their own are stood in for on both sides; slots 70-72, 89, 95, 96 and 98 of MakeForAge's target are
// recorded.
//
// Narrowed:
// - FindMatchingHair, MakeForAge: how often skins, filters, models and segments are counted up and down while held, and how
//   often an unchanging property of a skin is asked for, is not compared, only what is left of the counts at the end: no
//   caller sees more. The counting: 0xb98419, 0xb984e7, 0xb987f2-0xb98819; 0xb9b038, 0xb9b09e, 0xb9b0c4, 0xb9b15e-0xb9b318. The
//   properties: 0xb98301, 0xb9839d-0xb983a6, 0xb9860e, 0xb98628; 0xb9ae8e, 0xb9aea7, 0xb9af08, 0xb9aff0-0xb9b011, 0xb9b056-0xb9b077.
//   Compared: that the model and its shape node are held when the shape is asked for its material (0xb9b1ad, before their
//   release at 0xb9b1c1 / 0xb9b1fc and 0xb9b1e1 / 0xb9b20b).
// - PickRandomHair: how often its own filter is counted (0xb989be, 0xb98a2d) is not compared, for the same reason; it asks for no
//   skin's properties.
// - FindMatchingHair, MakeForAge: a skin or a hair tone the catalog finds always has its entry, used unchecked (0xb98396,
//   0xb987bb, 0xb9bd55).
// - PickRandomHair: the catalog's PickRandomType1 leaves its out key alone when it finds none, as the game's (0xb7a8e0) does.
// - The bool results are compared by al and the bool argument is a byte, the parts the originals set and read (0xb98804,
//   0xb9881c; 0xb98a33; 0xb9be0f, 0xb9bb47; Accept: 0xb93462, 0xb93469).
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "cas/OutfitHelpers.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cMaterialManager.h"
#include "sg/cShape.h"

namespace {

using namespace outfitfx;
using namespace nGZSceneGraph;
using nTSCASCore::SkinPtrVector;
using Fake = svcfx::Obj;

constexpr uint32_t kPersistCell = 0x10fc6bc, kCatalogCell = 0x10fc6c0, kMaterialManagerCell = 0x10f8fcc, kZeroKeyGuard = 0x10d9f64;

constexpr unsigned kPersist = 0, kCatalog = 1;
constexpr unsigned kSkins = 2, kSkinCount = 4;
constexpr unsigned kEntries = kSkins + kSkinCount;

// Colours of hair the catalog knows: slot 3 their entry.
constexpr unsigned kTones = kEntries + kSkinCount, kToneCount = 2;
constexpr unsigned kToneEntries = kTones + kToneCount;

// ApplyEntry(key, iid, out): a skin, or no.
uint32_t ApplyEntry(Fake *, uint32_t *args)
{
    LogKey(Pointer<const Key>(args[0]));
    Ev(*Pointer<uint32_t>(args[2]));
    return OneIn(8) ? Al(false) : (GiveFake(args[2], kSkins + gRng() % kSkinCount), Al(true));
}

uint32_t gFound; // one query in so many finds something
uint32_t FindSkins(Fake *, uint32_t *args)
{
    auto &found = *Pointer<SkinPtrVector>(args[0]);
    Ev(uint32_t(found.size()));
    LogSkinFilter(args[1]);
    Ev(args[2] & 0xff);
    if (OneIn(gFound))
        for (uint32_t n = 1 + gRng() % 3; n != 0; --n) found.push_back(&F(kSkins + gRng() % kSkinCount));
    return 0;
}

// The filter a hair tone is looked for with: what it lets through.
uint32_t FindTones(Fake *, uint32_t *args)
{
    auto &found = *Pointer<SkinPtrVector>(args[0]);
    Ev(uint32_t(found.size()));
    auto *const predicate = Pointer<nTSCASCore::cITSSkinBaseFilter>(args[1]);
    for (unsigned i = 0; i < kSkinCount; ++i)
        Ev(predicate->Accept(reinterpret_cast<nTSCASCore::cITSSkinEntryBase *>(&F(kEntries + i))));
    Ev(predicate->Accept(nullptr));
    Ev(predicate->AcceptsType(3));
    void *face = nullptr;
    Ev(predicate->QueryInterface(1, &face)), Ev(Word(face));
    Ev(predicate->AddRef()), Ev(predicate->Release());
    Ev(args[2] & 0xff);
    if (!OneIn(4)) found.push_back(&F(kTones + gRng() % kToneCount));
    return 0;
}

} // namespace

DIFF_TEST(cTSSimOutfitData_AddKeyToParts, 0xb931c0)
{
    CheckFunction(ctx, "AddKeyToParts", 0xb931c0, &nTSCASCore::AddKeyToParts, 1000, [](Rng &rng, auto add, bool) {
        nTSCASCore::KeysByPart byPart;
        for (uint32_t n = rng() % 6; n != 0; --n) {
            const Key key = RandomKey(rng);
            add(byPart, rng() % 8 ? rng() & rng() : 0x80000001, key);
        }
        Ev(uint32_t(byPart.size()));
        for (const auto &[part, keys] : byPart) Ev(uint32_t(part)), LogKeys(keys);
    });
}

DIFF_TEST(cTSSimOutfitData_FindMatchingHair, 0xb982a0)
{
    svcfx::Globals globals;
    globals.Set(kCatalogCell, &F(kCatalog));
    globals.SetWord(kZeroKeyGuard, uint32_t(INT32_MIN)); // the zero key's guard: built
    using Fn = bool(__thiscall *)(void *, const Key *, uint32_t, uint32_t, Key *);
    Check<Fn>(ctx, "FindMatchingHair", 0xb982a0, Body(&Obj::FindMatchingHair), 12000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        gFound = 1 + rng() % 8;
        F(kCatalog).Set(37, "xdx", 0, &ApplyEntry);
        F(kCatalog).Set(12, "xxxd", 0, &FindSkins);
        F(kCatalog).Set(18, "xxxd", 0, &FindTones);
        F(kCatalog).Set(6, "d", rng() % 4);

        static const uint32_t kAges[] = {1, 2, 4, 8, 0x10, 0x20, 0x40, 0x10, 0x40};
        const uint32_t age = kAges[rng() % 9], category = 1u << rng() % 13;
        Outfit outfit(1, rng);
        if (rng() % 3) outfit->mSpecies = 1;
        if (rng() % 3 == 0) outfit->mAges = 0x20;
        if (rng() % 2) outfit->mSkinTone = Key{}; // any
        if (rng() % 2) outfit->mHairTone = Key{};

        static Key families[kSkinCount], tones[kSkinCount], creators[kToneCount];
        const auto suits = [&rng](uint32_t mask) { return rng() % 8 ? mask : rng(); };
        for (unsigned i = 0; i < kSkinCount; ++i) {
            const unsigned skin = kSkins + i, entry = kEntries + i;
            families[i] = rng() % 3 ? RandomKey(rng) : rng() % 2 ? Key{} : outfit->mHairTone;
            tones[i] = rng() % 2 ? Key{} : RandomKey(rng);
            Answer<3>(skin, &F(entry));
            Answer<4>(skin, &families[i]);
            Answer<5>(skin, &tones[i]);
            Answer<6>(skin, &tones[i]);
            Answer<7>(skin, suits(category) & 0xffff);
            Answer<9>(skin, rng() % 4);
            AnswerKey<3>(entry, SomeKey(20 + i));
            Answer<13>(entry, "hair");
            Answer<17>(entry, &families[i]);
            Answer<19>(entry, suits(age));
            Answer<20>(entry, suits(outfit->mGenders));
            Answer<21>(entry, rng() % 4 ? 1 : 1 + rng() % 4);
            Answer<22>(entry, suits(1));
            Answer<25>(entry, rng() % 3 ? 0 : rng() % 16);
        }
        for (unsigned i = 0; i < kToneCount; ++i) {
            creators[i] = rng() % 2 ? Key{} : RandomKey(rng);
            Answer<3>(kTones + i, &F(kToneEntries + i));
            Answer<16>(kToneEntries + i, &creators[i]);
        }

        outfit->mFitness = rng() % 4;
        const Key hair = RandomKey(rng);
        Key match = rng() % 2 ? Key{} : RandomKey(rng);
        Ev(call(outfit, &hair, age, category, &match));
        LogKey(&match);
        LogRefs();
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_PickRandomHair, 0xb98960)
{
    svcfx::Globals globals;
    globals.Set(kCatalogCell, &F(kCatalog));
    globals.SetWord(kZeroKeyGuard, uint32_t(INT32_MIN));
    using Fn = bool(__thiscall *)(void *, uint32_t, Key *);
    Check<Fn>(ctx, "PickRandomHair", 0xb98960, Body(&Obj::PickRandomHair), 500, [](Rng &rng, auto call) {
        gRng.seed(rng());
        F(kCatalog).Set(38, "xx", 0, [](Fake *, uint32_t *args) -> uint32_t {
            LogSkinFilter(args[1]);
            if (OneIn(4)) return Al(false);
            return *Pointer<Key>(args[0]) = SomeKey(1 + gRng() % 7), Al(true);
        });
        Outfit outfit(1, rng);
        Key hair = RandomKey(rng);
        Ev(call(outfit, 1u << rng() % 7, &hair));
        LogKey(&hair);
        outfit.Capture();
    });
}

// ---- the whole Sim ----

namespace make {

using nTSCASCore::cITSSkinEntry;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cTSSkinEntry;

constexpr unsigned kManager = 2, kOwnSegment = 3, kSegment = 4, kModel = 5, kShape = 6, kMesh = 7, kMaterialManager = 8,
                   kMaterial = 9, kSceneResource = 10;

std::vector<cRZAutoRefCount<cTSSkinEntry>> gStored; // the skins the segment has, under the keys StoredKey(0) on
Key StoredKey(uint32_t index) { return Key{0xebcf3e27, 0x5000, 0x100 + index, 0}; }

void StoreSkins(Rng &rng, uint32_t age, uint32_t gender, uint32_t species)
{
    const difftest::NotCounted bookkeeping;
    gStored.clear();
    for (uint32_t n = 1 + rng() % 6; n != 0; --n) {
        cRZAutoRefCount<cTSSkinEntry> skin(new cTSSkinEntry);
        skin->SetKey(StoredKey(uint32_t(gStored.size())));
        skin->SetAge(rng() % 3 ? std::array<uint32_t, 4>{4, 8, 8, age}[rng() % 4] : rng() % 2 ? 1u << rng() % 7 : rng() & 0x7f);
        skin->SetGender(rng() % 5 ? gender : 1 + rng() % 3);
        skin->SetSpecies(species);
        skin->SetParts(rng() & rng() & 0x3fff);
        skin->SetFlags(rng() % 16);
        skin->SetFamily(RandomKey(rng));
        skin->SetSkinTone(RandomKey(rng));
        skin->SetHairTone(RandomKey(rng));
        skin->SetResourceKey(SomeKey(1 + rng() % 7));
        skin->SetFitness(rng() % 4);
        for (uint32_t i = rng() % 3; i != 0; --i) {
            nTSCASCore::cTSSkinMaterialOverride material;
            material.SetSubset(i == 1 ? "face" : "body");
            material.SetResourceKey(RandomKey(rng));
            skin->AddMaterialOverride(&material);
        }
        gStored.push_back(skin);
    }
}

// What a stored skin says of itself.
void LogEntry(cITSSkinEntryBase *base)
{
    const Key key = base->GetKey();
    LogKey(&key);
    for (uint32_t word : {base->GetSkinType(), base->GetVersion(), base->GetAge(), base->GetGender(), base->GetSpecies(),
                          base->GetParts(), base->GetFlags(), uint32_t(uint16_t(base->GetPriority()))})
        Ev(word);
    LogKey(base->GetCreator());
    LogKey(base->GetFamily());
    cRZAutoRefCount<cITSSkinEntry> skin;
    if (!base->QueryInterface(cITSSkinEntry::kInterfaceId, skin.AsPPVoid())) return Ev(0xbad);
    LogKey(skin->GetSkinTone());
    LogKey(skin->GetHairTone());
    Ev(skin->GetCategory()), Ev(skin->GetFitness());
    const Key model = skin->GetResourceKey();
    LogKey(&model);
    nTSCASCore::MaterialOverrideList materials;
    skin->GetMaterialOverrides(materials);
    Ev(uint32_t(materials.size()));
    for (nTSCASCore::cITSSkinMaterialOverride *material : materials) {
        LogText(material->GetSubset());
        Ev(material->GetShape());
        const Key materialKey = material->GetResourceKey();
        LogKey(&materialKey);
    }
    Ev(base->AddRef()), Ev(base->Release());
}

// Which skin the key names: one of those stored, or any.
cTSSkinEntry *SkinOf(const Key &key)
{
    const uint32_t index = key.instance - 0x100;
    return gStored.at(index < gStored.size() ? index : gRng() % gStored.size()).Get();
}

uint32_t gMissing; // one resource in so many is missing
ShapeNode *gNode;

void SetResources()
{
    Answer<3>(kPersist, &F(kManager));
    F(kPersist).Set(5, "xdxdd", 0, [](Fake *, uint32_t *args) -> uint32_t {
        const Key &key = *Pointer<const Key>(args[0]);
        LogKey(&key);
        Ev(*Pointer<uint32_t>(args[2]));
        if (OneIn(gMissing)) return Al(false);
        if (args[1] == cIResourceNode::kIid) return GiveFake(args[2], kModel), Al(true);
        return Al(SkinOf(key)->QueryInterface(args[1], Pointer<void *>(args[2])));
    });
    F(kPersist).Set(16, "xp", 0, [](Fake *, uint32_t *args) -> uint32_t { // SaveResource
        return LogEntry(Pointer<cITSSkinEntryBase>(args[0])), Al(!OneIn(4));
    });
    F(kPersist).Set(34, "xdx", 0, [](Fake *, uint32_t *args) -> uint32_t { // FindSegment
        LogKey(Pointer<const Key>(args[0]));
        Ev(*Pointer<uint32_t>(args[2]));
        return OneIn(10) ? Al(false) : (GiveFake(args[2], kOwnSegment), Al(true));
    });
    F(kOwnSegment).Set(19, "xx", 0, [](Fake *, uint32_t *args) -> uint32_t { // GetResourceKeyList
        auto &list = *Pointer<cIGZPersistResourceKeyList>(args[0]);
        auto *const filter = Pointer<cIGZPersistResourceKeyFilter>(args[1]);
        Ev(uint32_t(list.size()));
        const Key other = SomeKey(3);
        Ev(filter->IsKeyIncluded(&other.type));
        for (uint32_t i = 0; i < gStored.size(); ++i) {
            const Key key = StoredKey(i);
            Ev(filter->IsKeyIncluded(&key.type));
            list.push_back(key);
        }
        return uint32_t(list.size());
    });
    F(kManager).Set(34, "xx", 0, [](Fake *, uint32_t *args) -> uint32_t { // FindSegmentWithKey
        LogKey(Pointer<const Key>(args[0]));
        Ev(*Pointer<uint32_t>(args[1]));
        return OneIn(8) ? Al(false) : (GiveFake(args[1], kSegment), Al(true));
    });
    F(kSegment).Set(20, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { // TestForRecord
        return LogKey(Pointer<const Key>(args[0])), Al(OneIn(3));
    });

    // MaterialNameOf: the model and the shape node, which own the shape, are held then.
    F(kShape).Set(53, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
        Ev(uint32_t(F(kModel).refs)), Ev(uint32_t(gNode->refs));
        return LogText(Pointer<const char>(args[0])), OneIn(3) ? 0 : Word("a face's material");
    });
    F(kMaterialManager).Set(19, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return LogText(Pointer<const char>(args[0])), gRng() % 100;
    });
    F(kMaterialManager).Set(20, "d");
    F(kMaterialManager).Set(21, "d");
    F(kMaterialManager).Set(33, "xd", 0, [](Fake *, uint32_t *args) -> uint32_t {
        *Pointer<MaterialInfo>(args[0]) = {"", OneIn(10) ? nullptr : &F(kMaterial), nullptr, 1, 0};
        return args[0];
    });
    Answer<8>(kMaterial, &F(kSceneResource));
    F(kSceneResource).Set(22, "x", 0, [](Fake *, uint32_t *args) -> uint32_t {
        return *Pointer<Key>(args[0]) = SomeKey(1 + gRng() % 7), args[0];
    });

    F(kCatalog).Set(37, "xdx", 0, [](Fake *, uint32_t *args) -> uint32_t { // ApplyEntry
        const Key &key = *Pointer<const Key>(args[0]);
        LogKey(&key);
        Ev(*Pointer<uint32_t>(args[2]));
        return OneIn(6) ? Al(false) : Al(SkinOf(key)->QueryInterface(args[1], Pointer<void *>(args[2])));
    });
    F(kCatalog).Set(12, "xxxd", 0, [](Fake *, uint32_t *args) -> uint32_t { // FindType1Matching
        auto &found = *Pointer<SkinPtrVector>(args[0]);
        Ev(uint32_t(found.size()));
        LogSkinFilter(args[1]);
        Ev(args[2] & 0xff);
        for (uint32_t n = gRng() % 3; n != 0; --n) found.push_back(static_cast<cITSSkinEntry *>(gStored[gRng() % gStored.size()].Get()));
        return 0;
    });
}

cIGZUnknown *__cdecl StandShapeRef(cICompositionTreeNode *node)
{
    Ev(0x5a9e), Ev(svcfx::Norm(Word(node)));
    return OneIn(6) ? nullptr : gNode->Get();
}
void __cdecl StandFindShape(cIShapeRefNode *shapes, const char *name, cIShape **outShape, cIGeometryNode **outMesh)
{
    Ev(0x8120), Ev(Word(shapes) == Word(gNode)), LogText(name);
    const bool found = !OneIn(3);
    *outShape = found ? reinterpret_cast<cIShape *>(&F(kShape)) : nullptr;
    *outMesh = found ? reinterpret_cast<cIGeometryNode *>(&F(kMesh)) : nullptr;
}
uint32_t __fastcall StandMatchingHair(Outfit *self, void *, const Key *hair, uint32_t age, uint32_t category, Key *match)
{
    Ev(0x82a0);
    for (uint32_t word : {self->id, age, category}) Ev(word);
    LogKey(hair), LogKey(match);
    const bool found = !OneIn(4);
    if (found && !OneIn(3)) *match = SomeKey(1 + gRng() % 7);
    return Al(found);
}
uint32_t __fastcall StandRandomHair(Outfit *self, void *, uint32_t age, Key *hair)
{
    Ev(0x8960), Ev(self->id), Ev(age), LogKey(hair);
    if (OneIn(3)) return Al(false);
    return *hair = SomeKey(9), Al(true);
}

} // namespace make

DIFF_TEST(cTSSimOutfitData_MakeForAge, 0xb9ac90)
{
    using namespace make;
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    globals.Set(kCatalogCell, &F(kCatalog));
    globals.Set(kMaterialManagerCell, &F(kMaterialManager));
    globals.SetWord(kZeroKeyGuard, uint32_t(INT32_MIN));
    shape::StandIn findShapeRef{0xaeba70, &ShapeRefOfNodeOrSubtree, &StandShapeRef};
    shape::StandIn findShape{0xb98120, &nTSCASCore::FindShapeWithSubset, &StandFindShape};
    shape::StandIn matchingHair{0xb982a0, &Obj::FindMatchingHair, &StandMatchingHair};
    shape::StandIn randomHair{0xb98960, &Obj::PickRandomHair, &StandRandomHair};
    using Fn = bool(__thiscall *)(void *, uint32_t, void *, uint32_t);
    Check<Fn>(ctx, "MakeForAge", 0xb9ac90, Body(&Obj::MakeForAge), 8000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        gMissing = rng() % 2 ? 6 : 1000;
        ShapeNode node;
        gNode = &node;
        SetResources();

        Outfit outfit(1, rng), target(2, rng);
        if (rng() % 3) outfit->mSpecies = 1;
        if (rng() % 3 == 0) outfit->mAges = 0x20;
        const uint32_t age = rng() % 3 ? 1u << rng() % 7 : 0x40;
        StoreSkins(rng, age, target->mGenders, outfit->mSpecies);
        for (uint32_t i = 0; i < 13; ++i) {
            for (uint32_t part : {1u, 2u, 4u, 8u}) {
                if (rng() % 2) outfit->mPartKeys[OutfitPartMapKey(part, 1u << i)] = RandomKeys(rng, 3);
                if (rng() % 2) target->mPartKeys[OutfitPartMapKey(part, 1u << i)] = RandomKeys(rng, 1);
            }
        }
        RecordLists(target);
        target.Record(95, "o", 0, [](Outfit &, const uint32_t *) -> uint32_t { // MergeFrom goes by the source's valid parts
            return Ev((*gOutfits[0])->mValidParts), Al(OneIn(2));
        });
        target.Record(89, "", 0, [](Outfit &self, const uint32_t *) -> uint32_t { // SelectDefaultSkeleton
            return Ev(self->mAges), LogKey(&self->mHairTone), 0;
        });
        target.Record(96, "", 0, [](Outfit &self, const uint32_t *) -> uint32_t { // SelectSkinToneParts
            return LogPartKeys(self->mPartKeys), 0;
        });
        target.Record(98, "dd", 0, [](Outfit &self, const uint32_t *) -> uint32_t {
            return Ev(self->mValidParts), self->mValidParts = 0, 0;
        });

        static const uint32_t kFlags[] = {0, 1, 0x100, 1}; // bools with the bytes above them left over
        Ev(call(outfit, age, rng() % 50 ? target.bytes : nullptr, kFlags[rng() % 4]));
        for (auto &skin : gStored) Ev(skin->AddRef()), Ev(skin->Release()), LogEntry(skin.Get());
        gStored.clear();
        LogRefs();
        Ev(node.refs);
        outfit.Capture();
        target.Capture();
    });
}
