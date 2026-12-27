// Differential tests for what nTSCASCore::cTSSimOutfitData puts on a Sim's model and takes off it: HasAllValidParts 0xb93780,
// IsPet 0xb9aa90, RemovePartKey 0xba2fc0, SelectSkinToneParts 0xba70d0, ApplyParts 0xba76e0, ApplyPart 0xba78d0, WearParts
// 0xba7d50, ApplyDefaultParts 0xba73e0, UndoSkins 0xb93300, TakeOffSkin 0xbaa020; and the small free functions BodyPartOf
// 0xb5b6b0, SkinWordOf 0xb5fce0, SkinNameOf 0xb5fd70 and IsSameId 0x4f5de0 (the world: tests/cas_sim_outfit_data_fixture.h).
//
// Services, nodes and shapes are fakes, the skin extensions our real ones (both sides call them through their vtables).
// The outfit's own slots and the callees with tests of their own are recorded or stood in for on both sides (those of
// ApplyPart and WearParts, 0xb99440, 0xb98d50, 0xba7d90 and 0xba9910: tests/cas_sim_outfit_data_wear.cpp).
//
// Narrowed:
// - SelectSkinToneParts: a skin the catalog finds always has its entry, used unchecked (0xba732a-0xba7334).
// - ApplyDefaultParts, TakeOffSkin: how often shapes and extensions are counted up and down while held is not compared, only
//   what is left at the end.
// - TakeOffSkin: every pair of the skin has its shape node: the original uses it unchecked (0xbaa0da).
// - TakeOffSkin: the time is the C runtime's clock(), the image's own (0x1ba00b) or ours: the original's is a stand-in's
//   answer, ours is checked to lie between the clock before and after the call.
// - The bool results are compared by al, the part of eax the originals set (0xb93780, 0xb9aa90, 0xba2fc0, 0x4f5de0).
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "cas/BodyPartIds.h"
#include "cas/OutfitHelpers.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cSkinExtension.h"
#include "simantics/ServiceRefVector.h"

#include <ctime>

namespace {

using namespace outfitfx;
using namespace nGZSceneGraph;
using nTSCASCore::SkinPtrVector;
using Fake = svcfx::Obj;

constexpr uint32_t kCatalogCell = 0x10fc6c0, kBodyPartCell = 0x10faf70;

} // namespace

// ---- the small ones ----

DIFF_TEST(cTSSimOutfitData_IsPet, 0xb9aa90)
{
    Check<bool(__thiscall *)(void *)>(ctx, "IsPet", 0xb9aa90, Body(&Obj::IsPet), 200, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        outfit->mSpecies = rng() % 2 ? 1u << rng() % 32 : rng() % 20;
        Ev(call(outfit));
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_HasAllValidParts, 0xb93780)
{
    Check<bool(__thiscall *)(void *)>(ctx, "HasAllValidParts", 0xb93780, Body(&Obj::HasAllValidParts), 1000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        Outfit outfit(1, rng);
        // Asked again for every part: one answer in twenty misses some.
        outfit.Record(21, "", 0, [](Outfit &, const uint32_t *) -> uint32_t {
            return OneIn(20) ? gRng() : gRng() | 0x7f;
        });
        Ev(call(outfit));
        outfit.Capture();
    });
}

DIFF_TEST(cTSSimOutfitData_IsSameId, 0x4f5de0)
{
    using Fn = bool(__thiscall *)(const void *, const void *);
    const Fn original = ctx.Original<Fn>(0x4f5de0);
    Rng rng(0x4f5de0);
    for (uint32_t i = 0; i < 500; ++i) {
        const Key a{rng(), rng(), rng(), rng()};
        Key b = a;
        if (rng() % 3) (&b.type)[rng() % 4] ^= 1u << rng() % 32;
        ++ctx.cases;
        if (original(&a, &b) != nTSCASCore::IsSameId(a, b)) return ctx.Fail("IsSameId case %u differs", i);
    }
}

DIFF_TEST(cTSSimOutfitData_BodyPartOf, 0xb5b6b0)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(uint32_t, uint32_t)>(0xb5b6b0);
    Rng rng(0xb5b6b0);
    for (uint32_t i = 0; i < 2000; ++i) {
        const uint32_t species = rng() % 5 ? 1u << rng() % 4 : rng() % 32;
        const uint32_t part = rng() % 4 ? 1u << rng() % 16 : rng() & 0xffff;
        ++ctx.cases;
        const uint32_t theirs = original(species, part), mine = nTSCASCore::BodyPartOf(species, part);
        if (theirs != mine) return ctx.Fail("BodyPartOf(%x, %x): %x, ours %x", species, part, theirs, mine);
    }
}

DIFF_TEST(cTSSimOutfitData_SkinWordOf, 0xb5fce0)
{
    const auto original = ctx.Original<uint32_t(__cdecl *)(uint32_t)>(0xb5fce0);
    for (uint32_t id : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
        ++ctx.cases;
        if (original(id) != nTSCASCore::SkinWordOf(id)) return ctx.Fail("SkinWordOf(%x) differs", id);
    }
}

DIFF_TEST(cTSSimOutfitData_SkinNameOf, 0xb5fd70)
{
    const auto original = ctx.Original<const char *(__cdecl *)(uint32_t)>(0xb5fd70);
    for (uint32_t id : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
        ++ctx.cases;
        const std::string theirs = original(id), mine = nTSCASCore::SkinNameOf(id);
        if (theirs != mine) return ctx.Fail("SkinNameOf(%x): \"%s\", ours \"%s\"", id, theirs.c_str(), mine.c_str());
    }
}

// ---- the keys ----

DIFF_TEST(cTSSimOutfitData_RemovePartKey, 0xba2fc0)
{
    using Fn = bool(__thiscall *)(void *, uint32_t, uint32_t, const Key *);
    Check<Fn>(ctx, "RemovePartKey", 0xba2fc0, Body(&Obj::RemovePartKey), 3000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        Outfit outfit(1, rng);
        const uint32_t part = 1u << rng() % 3;
        const uint32_t category = rng() % 3 ? 1u << rng() % 4 : rng() % 5 ? rng() % 64 : rng();
        for (uint32_t i = 0; i < 4; ++i)
            if (rng() % 3) outfit->mPartKeys[OutfitPartMapKey(1u << rng() % 3, 1u << rng() % 4)] = RandomKeys(rng, 5);
        if (rng() % 2) outfit->mPartKeys[OutfitPartMapKey(part, category)] = RandomKeys(rng, 5);
        outfit.Record(79, "ddk", 0, [](Outfit &, const uint32_t *) -> uint32_t { return Al(OneIn(4)); });
        const Key key = RandomKey(rng);
        Ev(call(outfit, rng() % 4 ? part : part | rng() << 16, category, &key));
        outfit.Capture();
    });
}

namespace {

constexpr unsigned kCatalog = 1, kSkins = 2, kSkinCount = 4, kEntries = kSkins + kSkinCount;

// FindType1 (slot 11) takes nine words, more than the fakes' generic slots. The masks and the category are bytes and a word.
void __fastcall FindType1(Fake *, void *, SkinPtrVector *out, uint32_t ages, uint32_t genders, const Key *skinTone,
                          const Key *hairTone, uint32_t species, uint32_t parts, uint32_t category, const Key *creator)
{
    Ev(0xf17d);
    for (uint32_t word : {uint32_t(out->size()), ages & 0xff, genders & 0xff, species & 0xff, parts, category & 0xffff}) Ev(word);
    for (const Key *key : {skinTone, hairTone, creator}) LogKey(key);
    out->clear();
    for (uint32_t n = gRng() % 5; n != 0; --n) out->push_back(&F(kSkins + gRng() % kSkinCount));
}

} // namespace

DIFF_TEST(cTSSimOutfitData_SelectSkinToneParts, 0xba70d0)
{
    svcfx::Globals globals;
    globals.Set(kCatalogCell, &F(kCatalog));
    Check<void(__thiscall *)(void *)>(ctx, "SelectSkinToneParts", 0xba70d0, Body(&Obj::SelectSkinToneParts), 2000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        F(kCatalog).table[11] = reinterpret_cast<void *>(&FindType1);
        static uint32_t fitness;
        fitness = rng() % 4;
        for (unsigned i = 0; i < kSkinCount; ++i) {
            F(kSkins + i).Set(3, "", &F(kEntries + i));
            F(kSkins + i).Set(9, "", 0, [](Fake *, uint32_t *) -> uint32_t {
                return OneIn(4) ? fitness : gRng() % 4; // mostly none of the Sim's
            });
            F(kEntries + i).Set(3, "x", 0, [](Fake *self, uint32_t *args) -> uint32_t {
                *Pointer<Key>(args[0]) = SomeKey(self->id);
                return args[0];
            });
        }
        Outfit outfit(1, rng);
        const Key tones[2] = {RandomKey(rng), RandomKey(rng)};
        outfit.Record(22, "", 0, [](Outfit &, const uint32_t *) -> uint32_t { return OneIn(3) ? 0x40 : gRng(); });
        outfit.Record(23, "", rng());
        outfit.Record(24, "", rng());
        outfit.Record(28, "", &tones[0]);
        outfit.Record(29, "", &tones[1]);
        outfit.Record(40, "", fitness);
        outfit.Record(70, "ddk");
        outfit.Record(82, "dd");
        if (rng() % 3) outfit->mSpecies = 1;
        call(outfit);
        outfit.Capture();
    });
}

// ---- dressing the model ----

namespace {

uint32_t gSpecies;
void RecordSpecies(Outfit &outfit, Rng &rng)
{
    static const uint32_t kSpecies[] = {1, 1, 1, 2, 4, 8, 3, 0x10};
    gSpecies = kSpecies[rng() % 8];
    outfit.Record(24, "", gSpecies);
    outfit.Record(25, "", rng() % 2 ? 0x3fff : rng());
}

void __fastcall StandApplyPart(Outfit *self, void *, void *model, uint32_t category, uint32_t part, uint32_t undoFirst,
                               uint32_t neverReuse)
{
    Ev(0xa9b1);
    Ev(self->id);
    Ev(svcfx::Norm(Word(model)));
    for (uint32_t word : {category, part, undoFirst & 0xff, neverReuse & 0xff}) Ev(word);
}

constexpr uint32_t kFlags[] = {0, 1, 0x100, 1}; // bools with the bytes above them left over

} // namespace

DIFF_TEST(cTSSimOutfitData_ApplyParts, 0xba76e0)
{
    svcfx::Globals globals;
    globals.Set(kCatalogCell, &F(kCatalog));
    shape::StandIn applyPart{0xba78d0, &Obj::ApplyPart, &StandApplyPart};
    using Fn = void(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t);
    Check<Fn>(ctx, "ApplyParts", 0xba76e0, Body(&Obj::ApplyParts), 6000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        Outfit outfit(1, rng);
        RecordSpecies(outfit, rng);
        outfit.Record(19, "", 0, [](Outfit &, const uint32_t *) -> uint32_t { return Al(!OneIn(4)); });
        outfit.Record(44, "ddb", 0, [](Outfit &, const uint32_t *) -> uint32_t { return Al(OneIn(2)); });
        static const uint32_t kAges[] = {1, 2, 8, 0x10, 0x20, 0x21, 0};
        outfit.Record(22, "", kAges[rng() % 7]);
        uint32_t parts = rng() & 0x3fff;
        if (rng() % 3 == 0) parts = rng() % 2 ? 0 : 0xffffffff;
        else if (rng() % 3 == 0) parts = std::array<uint32_t, 6>{4, 8, 0x10, 0x14, 0x1c, 1}[rng() % 6];
        else if (rng() % 8 == 0) parts = rng();
        call(outfit, rng() % 16 ? &F(2) : nullptr, rng() % 4 ? 1u << rng() % 13 : 0xffffffff, parts, kFlags[rng() % 4],
             kFlags[rng() % 4]);
        outfit.Capture();
    });
}

namespace {

// The three functions of the class ApplyPart calls: which keys to wear, the default ones, and wearing them.
void PushKeys(ResourceKeyVector *keys)
{
    LogKeys(*keys);
    for (uint32_t n = gRng() % 3; n != 0; --n) keys->push_back(RandomKey(gRng));
}
uint32_t __fastcall StandCollectWorn(Outfit *self, void *, uint32_t category, uint32_t part, uint32_t orDefault,
                                     ResourceKeyVector *keys, uint8_t *overridden)
{
    Ev(0x9440);
    for (uint32_t word : {self->id, category, part, orDefault & 0xff, uint32_t(*overridden)}) Ev(word);
    PushKeys(keys);
    if (OneIn(3)) *overridden = 1;
    return Al(!OneIn(5));
}
uint32_t __fastcall StandCollectDefault(Outfit *self, void *, uint32_t category, uint32_t part, ResourceKeyVector *keys,
                                        uint32_t append)
{
    Ev(0x8d50);
    for (uint32_t word : {self->id, category, part, append & 0xff}) Ev(word);
    PushKeys(keys);
    return Al(OneIn(2));
}
uint32_t __fastcall StandWear(Outfit *self, void *, ResourceKeyVector *keys, void *model, uint32_t flags, uint32_t part,
                              uint32_t neverReuse)
{
    Ev(0x7d50);
    for (uint32_t word : {self->id, svcfx::Norm(Word(model)), flags, part, neverReuse & 0xff}) Ev(word);
    LogKeys(*keys);
    return OneIn(2) ? 0 : gRng() % 3;
}

} // namespace

DIFF_TEST(cTSSimOutfitData_ApplyPart, 0xba78d0)
{
    svcfx::Globals globals;
    globals.Set(kCatalogCell, &F(kCatalog));
    shape::StandIn collectWorn{0xb99440, &Obj::CollectWornKeys, &StandCollectWorn};
    shape::StandIn collectDefault{0xb98d50, &Obj::CollectDefaultKeys, &StandCollectDefault};
    shape::StandIn wear{0xba7d50, &Obj::WearParts, &StandWear};
    using Fn = void(__thiscall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t);
    Check<Fn>(ctx, "ApplyPart", 0xba78d0, Body(&Obj::ApplyPart), 6000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        F(kCatalog).Set(5, "d", rng());
        Outfit outfit(1, rng);
        outfit.Record(107, "pd");
        outfit.Record(46, "d", rng());
        const uint32_t part = rng() % 8 ? 1u << rng() % 14 : rng() % 0x8000;
        call(outfit, &F(2), rng() % 2 ? 0x80 : 1u << rng() % 13, part, kFlags[rng() % 4], kFlags[rng() % 4]);
        outfit.Capture();
    });
}

namespace {

template <uint32_t kTag>
uint32_t __fastcall StandWearSpecies(Outfit *self, void *, ResourceKeyVector *keys, void *model, uint32_t flags, uint32_t part,
                                     uint32_t neverReuse)
{
    Ev(kTag);
    return StandWear(self, nullptr, keys, model, flags, part, neverReuse);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_WearParts, 0xba7d50)
{
    shape::StandIn human{0xba7d90, &Obj::WearHumanSkins, &StandWearSpecies<0x7d90>};
    shape::StandIn pet{0xba9910, &Obj::WearPetSkins, &StandWearSpecies<0x9910>};
    using Fn = uint32_t(__thiscall *)(void *, ResourceKeyVector *, void *, uint32_t, uint32_t, uint32_t);
    Check<Fn>(ctx, "WearParts", 0xba7d50, Body(&Obj::WearParts), 500, [](Rng &rng, auto call) {
        gRng.seed(rng());
        Outfit outfit(1, rng);
        outfit.Record(24, "", rng() % 2 ? 1 : rng() % 16);
        ResourceKeyVector keys = RandomKeys(rng, 3);
        Ev(call(outfit, &keys, &F(2), rng(), rng(), kFlags[rng() % 4]));
        outfit.Capture();
    });
}

namespace {

constexpr unsigned kBodyParts = 1, kModel = 2, kMesh = 3, kShape = 4, kLinked = 5, kLinkedCount = 3,
                   kCopies = kLinked + kLinkedCount;

void __cdecl StandUndoSkinsWithWord(cIObjectGraphNode *node, uint32_t word)
{
    Ev(0x0d06);
    Ev(svcfx::Norm(Word(node)));
    Ev(word);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_ApplyDefaultParts, 0xba73e0)
{
    svcfx::Globals globals;
    globals.Set(kBodyPartCell, &F(kBodyParts));
    shape::StandIn undoSkins{0xaea4b0, &UndoSkinsWithWord, &StandUndoSkinsWithWord};
    using Fn = void(__thiscall *)(void *, void *, void *);
    Check<Fn>(ctx, "ApplyDefaultParts", 0xba73e0, Body(&Obj::ApplyDefaultParts), 2000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        F(kBodyParts).Set(52, "ddd", 0, [](Fake *, uint32_t *) -> uint32_t { return OneIn(4) ? 0 : Word(&F(kShape)); });
        F(kBodyParts).Set(53, "dddxxx", 0, [](Fake *, uint32_t *args) -> uint32_t {
            auto &linked = *Pointer<ServiceRefVector>(args[3]);
            Ev(linked.Size());
            Ev(args[4] != 0), Ev(args[5] != 0);
            for (uint32_t n = gRng() % (kLinkedCount + 1); n != 0; --n) linked.PushBack(&F(kLinked + gRng() % kLinkedCount));
            return 0;
        });
        for (unsigned i = 0; i < kLinkedCount; ++i) {
            F(kLinked + i).Set(15, "ddxp", 0, [](Fake *self, uint32_t *args) -> uint32_t {
                Ev(*Pointer<uint32_t>(args[2]));
                return OneIn(6) ? 0 : GiveFake(args[2], self->id - 200 + kLinkedCount);
            });
        }
        Outfit outfit(1, rng);
        RecordSpecies(outfit, rng);
        outfit.Record(22, "", 1u << rng() % 7);
        outfit.Record(23, "", 1u << rng() % 2);
        outfit.Record(97, "pppdxb", 0, [](Outfit &, const uint32_t *args) -> uint32_t { return LogText(Pointer<const char>(args[4])), 0; });
        call(outfit, rng() % 16 ? &F(kModel) : nullptr, rng() % 16 ? &F(kMesh) : nullptr);
        LogRefs();
        outfit.Capture();
    });
}

// ---- undressing it ----

namespace {

constexpr uint32_t kWord = 7;
void __fastcall StandTakeOffSkin(Outfit *self, void *, cISkinExtension *skin) { Ev(0x7a0f), Ev(self->id), Ev(SkinIndex(skin)); }

} // namespace

DIFF_TEST(cTSSimOutfitData_UndoSkins, 0xb93300)
{
    shape::StandIn takeOff{0xbaa020, &Obj::TakeOffSkin, &StandTakeOffSkin};
    using Fn = void(__thiscall *)(void *, void *, uint32_t);
    Check<Fn>(ctx, "UndoSkins", 0xb93300, Body(&Obj::UndoSkins), 2000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        MakeSkins(rng() % 6);
        for (uint32_t i = 0; i < gSkins.size(); ++i) {
            gSkins[i]->SetWord(rng() % 2 ? kWord : rng() % 16);
            if (i + 1 < gSkins.size()) gSkins[i]->SetNext(gSkins[i + 1].Get());
        }
        // FindExtension(iid, out, start): the start itself, or a later one, or none; "yes" without one ends it too.
        F(1).Set(24, "dxx", 0, [](Fake *, uint32_t *args) -> uint32_t {
            Ev(*Pointer<uint32_t>(args[1]));
            uint32_t at = 0;
            if (args[2]) {
                while (static_cast<cIExtension *>(gSkins.at(at).Get()) != Pointer<cIExtension>(args[2])) ++at;
            }
            Ev(at);
            if (OneIn(5)) ++at;
            if (at >= gSkins.size()) return Al(OneIn(4));
            gSkins[at]->AddRef();
            Give(args[1], gSkins[at].Get());
            return Al(true);
        });
        Outfit outfit(1, rng);
        call(outfit, rng() % 16 ? &F(1) : nullptr, kWord);
        DropSkins();
        outfit.Capture();
    });
}

namespace {

void __cdecl StandUndoSkin(cISkinExtension *skin) { Ev(0x0d05), Ev(SkinIndex(skin)); }

constexpr unsigned kOwner = 1, kPairShapes = 2, kPairShapeCount = 4, kRefs = kPairShapes + kPairShapeCount, kRefCount = 5,
                   kOtherOwner = kRefs + kRefCount;

} // namespace

DIFF_TEST(cTSSimOutfitData_TakeOffSkin, 0xbaa020)
{
    shape::CodePatch clockStand{0x1ba00b, reinterpret_cast<const void *>(&StandClock)};
    shape::StandIn undoSkin{0xaea360, &UndoSkin, &StandUndoSkin};
    using Fn = void(__thiscall *)(void *, void *);
    Check<Fn>(ctx, "TakeOffSkin", 0xbaa020, Body(&Obj::TakeOffSkin), 2000, [](Rng &rng, auto call) {
        gRng.seed(rng());
        QuietRefs();
        ShapeNode shapes[2];
        for (ShapeNode &node : shapes)
            for (unsigned i = 0; i < kPairShapeCount; ++i) node.hasShape[kPairShapes + i] = rng() % 3 != 0;
        for (unsigned owner : {kOwner, kOtherOwner}) {
            F(owner).Set(23, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { // RemoveExtension: a skin or a fake
                for (uint32_t i = 0; i < gSkins.size(); ++i)
                    if (static_cast<cIExtension *>(gSkins[i].Get()) == Pointer<cIExtension>(args[0])) return Ev(i), 0;
                return Ev(svcfx::Norm(args[0])), 0;
            });
        }
        for (unsigned i = 0; i < kRefCount; ++i)
            F(kRefs + i).Set(18, "", rng() % 4 ? &F(rng() % 2 ? kOwner : kOtherOwner) : nullptr); // GetOwner

        MakeSkins(3);
        for (auto &skin : gSkins) skin->SetOwner(reinterpret_cast<cIObjectGraphNode *>(&F(kOwner)));
        cISkinExtension *const skin = gSkins[rng() % 3].Get();
        for (uint32_t n = rng() % 4; n != 0; --n) {
            cIGZUnknown *const node = shapes[rng() % 2].Get();
            skin->AddPair(node, reinterpret_cast<cIGZUnknown *>(&F(kPairShapes + rng() % kPairShapeCount)));
        }
        for (uint32_t n = rng() % 6; n != 0; --n)
            skin->PushRef(rng() % 6 ? reinterpret_cast<cIGZUnknown *>(&F(kRefs + rng() % kRefCount)) : nullptr);

        Outfit outfit(1, rng);
        for (uint32_t n = rng() % 5; n != 0; --n) {
            const Key key = SomeKey(rng() % 8);
            nTSCASCore::KeptSkin &kept = outfit->mKeptSkins[{key.type, key.group, key.instance, key.resource}];
            kept.mModel = &F(kModel);
            kept.mSkin = gSkins[rng() % 3];
            kept.mTakenOffAt = 0xffffffff;
            kept.mExtensions.clear();
            for (uint32_t i = rng() % 3; i != 0; --i) {
                auto *const extension = reinterpret_cast<cIExtension *>(&F(kRefs + rng() % kRefCount));
                kept.mExtensions.push_back({reinterpret_cast<cIObjectGraphNode *>(&F(kOwner)), cRZAutoRefCount<cIExtension>(extension)});
            }
        }

        const uint32_t before = std::clock();
        call(outfit, skin);
        const uint32_t after = std::clock();

        LogKeptSkins(outfit->mKeptSkins, call.original, before, after);
        LogRefs();
        Ev(shapes[0].refs), Ev(shapes[1].refs);
        outfit->mKeptSkins.clear();
        DropSkins();
        outfit.Capture();
    });
}
