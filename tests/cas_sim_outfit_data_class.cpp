// Tests for nTSCASCore::cTSSimOutfitData as a class: its three vtables (0xe8b25c, 0xe8b430 at +4, 0xe8b444 at +8), the
// constructor 0xb922d0 (with ResetPartValues 0xba6a60), the destructor 0xb928f0, Release 0xba2e50, the class object's Create
// 0xb98ce0; the slots that only read or write a member; and those that replace a whole member: SetSkinTone 0xba6ea0,
// SetCoatLayers 0xba6d60, SetPsdNames 0xba6de0, SetPbdNames 0xba6cd0, SetPaccNames 0xba6ca0, SetKeepSkins 0xba6930,
// SetKeptSkinsModel 0xba6970, CopyKeptSkinsFrom 0xb93810 (the world: tests/cas_sim_outfit_data_fixture.h).
//
// Not compared:
// - SetCoatLayers, SetPsdNames, SetPbdNames, SetPaccNames: how much spare room the outfit's list and its texts keep. The
//   originals assign over what is there (0xba6d89, 0xba6dfa, 0xba6cea, 0xba6cba), ours takes a copy; what is left once the
//   outfit is gone is compared (nothing). Nor the reference counts of the texts in a list, which nobody counts.
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"
#include "heap_poison.h"
#include "vt_pairs.h"

#include <algorithm>
#include <memory>

namespace {

using namespace outfitfx;

template <unsigned Face> const void *TableOfFace() { return OurFaces().face[Face]; }
const vtpair::Entry kOutfitPairs[] = {
    {"nTSCASCore::cTSSimOutfitData", Obj::kVTable, &TableOfFace<0>},
    {"nTSCASCore::cTSSimOutfitData (cITSBinableResource)", Obj::kBinableVTable, &TableOfFace<1>},
    {"nTSCASCore::cTSSimOutfitData (cIGZSelfDescribing)", Obj::kSelfDescribingVTable, &TableOfFace<2>},
};
REGISTER_VT_PAIRS(kOutfitPairs);

constexpr uint32_t kFaceTables[] = {Obj::kVTable, Obj::kBinableVTable, Obj::kSelfDescribingVTable};

// The three vtable words of an outfit that `original` code made or ours did.
void CheckTables(difftest::Context &ctx, const char *name, const void *outfit, bool original)
{
    for (uint32_t face = 0; face < 3; ++face) {
        if (!vtpair::IsTableOf(shape::Word(outfit, 4 * face), original ? vtpair::Side::Original : vtpair::Side::Ours, kFaceTables[face]))
            ctx.Fail("%s: not the vtable of face %u (%s)", name, face, original ? "original" : "ours");
    }
}

// The slot of our vtable that holds a virtual member.
template <class M> uint32_t SlotOf(M member)
{
    uint32_t offset;
    return shape::VcallThunkOffset(shape::MemberCodeWord(member), &offset) ? offset / 4 : ~0u;
}

} // namespace

// Each of our virtual members is in the slot where the game's vtable holds the function it stands for.
DIFF_TEST(cTSSimOutfitData_SlotOrder, 0xb9d6f0)
{
    const struct {
        uint32_t rva;
        uint32_t slot;
    } kSlots[] = {
        {0xb9d6f0, SlotOf(&Obj::QueryInterface)},
        {0x18e960, SlotOf(&Obj::AddRef)},
        {0xba2e50, SlotOf(&Obj::Release)},
        {0xb81760, SlotOf(&Obj::GetKey)},
        {0xba6c10, SlotOf(&Obj::SetKey)},
        {0x15e550, SlotOf(&Obj::GetType)},
        {0x15e970, SlotOf(&Obj::GetGroup)},
        {0x15f390, SlotOf(&Obj::GetInstance)},
        {0xba6f40, SlotOf(&Obj::SetType)},
        {0xba6ba0, SlotOf(&Obj::SetGroup)},
        {0xba6bf0, SlotOf(&Obj::SetInstance)},
        {0x147d00, SlotOf(&Obj::GetRefCount)},
        {0xb93940, SlotOf(&Obj::CopyFrom)},
        {0xb93910, SlotOf(&Obj::CopyAllFrom)},
        {0xb98a50, SlotOf(&Obj::FillMissingHair)},
        {0xba6f60, SlotOf(&Obj::SetWearOverrides)},
        {0xb9d6c0, SlotOf(&Obj::GetProduct)},
        {0xb94ce0, SlotOf(&Obj::GetCreator)},
        {0xb9aa80, SlotOf(&Obj::IsBaseGameProduct)},
        {0xbaa270, SlotOf(&Obj::WearsOverrides)},
        {0xb93780, SlotOf(&Obj::HasAllValidParts)},
        {0x1674d0, SlotOf(&Obj::GetValidParts)},
        {0x145520, SlotOf(&Obj::GetAges)},
        {0x169f60, SlotOf(&Obj::GetGenders)},
        {0xba9f80, SlotOf(&Obj::GetSpecies)},
        {0x16e970, SlotOf(&Obj::GetAllowedParts)},
        {0xb9aa50, SlotOf(&Obj::GetHeadParts)},
        {0xba9f90, SlotOf(&Obj::GetStretch)},
        {0xba7d40, SlotOf(&Obj::GetSkinTone)},
        {0x237d60, SlotOf(&Obj::GetHairTone)},
        {0x1d3ae0, SlotOf(&Obj::GetEyeColor)},
        {0x4e4420, SlotOf(&Obj::GetAltEyeColor)},
        {0xb9bea0, SlotOf(&Obj::GetPetBodyOption)},
        {0x24bdb0, SlotOf(&Obj::GetCoatFlags)},
        {0xa6cc50, SlotOf(&Obj::GetCoatLayers)},
        {0x558330, SlotOf(&Obj::GetPsdNames)},
        {0x60d700, SlotOf(&Obj::GetPbdNames)},
        {0xb9be90, SlotOf(&Obj::GetPaccNames)},
        {0x5b17f0, SlotOf(&Obj::GetCoatShapeMod)},
        {0x1c6e40, SlotOf(&Obj::GetSkeletonKey)},
        {0x1674c0, SlotOf(&Obj::GetFitness)},
        {0x6f6de0, SlotOf(&Obj::GetActiveCategory)},
        {0xb993b0, SlotOf(&Obj::FindPartKeys)},
        {0xb9a8e0, SlotOf(&Obj::FindOverridePartKeys)},
        {0xb9a9e0, SlotOf(&Obj::HasPartKeys)},
        {0x1cc670, SlotOf(&Obj::GetKeptSkinsModel)},
        {0xb99410, SlotOf(&Obj::GetPartValue)},
        {0xbaa250, SlotOf(&Obj::HasPartFlags)},
        {0xba69d0, SlotOf(&Obj::SetCreator)},
        {0xba6e10, SlotOf(&Obj::SetProduct)},
        {0x1e4d40, SlotOf(&Obj::SetAges)},
        {0x3a6450, SlotOf(&Obj::SetGenders)},
        {0xba6f10, SlotOf(&Obj::SetSpecies)},
        {0xba6f70, SlotOf(&Obj::UpdateAllowedParts)},
        {0xba6f30, SlotOf(&Obj::SetStretch)},
        {0xba6ea0, SlotOf(&Obj::SetSkinTone)},
        {0xba6be0, SlotOf(&Obj::SetHairTone)},
        {0xb81c80, SlotOf(&Obj::SetEyeColor)},
        {0xb81970, SlotOf(&Obj::SetAltEyeColor)},
        {0xba6d00, SlotOf(&Obj::SetPetBodyOption)},
        {0x3af6b0, SlotOf(&Obj::SetCoatFlags)},
        {0xba6d60, SlotOf(&Obj::SetCoatLayers)},
        {0xba6de0, SlotOf(&Obj::SetPsdNames)},
        {0xba6cd0, SlotOf(&Obj::SetPbdNames)},
        {0xba6ca0, SlotOf(&Obj::SetPaccNames)},
        {0xba6da0, SlotOf(&Obj::SetCoatShapeMod)},
        {0xb90930, SlotOf(&Obj::SetSkeletonKey)},
        {0x3bdbd0, SlotOf(&Obj::SetFitness)},
        {0x3326e0, SlotOf(&Obj::SetValidParts)},
        {0xba6920, SlotOf(&Obj::SetActiveCategory)},
        {0xb92df0, SlotOf(&Obj::AddPartKey)},
        {0xb92e90, SlotOf(&Obj::AddOverridePartKey)},
        {0xb92d60, SlotOf(&Obj::AddPartKeys)},
        {0xba6b10, SlotOf(&Obj::SetPartKey)},
        {0xba6c60, SlotOf(&Obj::SetOverridePartKey)},
        {0xba6ab0, SlotOf(&Obj::SetPartKeys)},
        {0xb94920, SlotOf(&Obj::CopyCategory)},
        {0xb94a20, SlotOf(&Obj::CopyPartsFrom)},
        {0xb949e0, SlotOf(&Obj::CopyCategoriesFrom)},
        {0xba2fc0, SlotOf(&Obj::RemovePartKey)},
        {0xba2e90, SlotOf(&Obj::RemoveMatchingPartKeys)},
        {0xb93650, SlotOf(&Obj::ClearCategory)},
        {0xb93670, SlotOf(&Obj::ClearPartKeys)},
        {0xb936e0, SlotOf(&Obj::ClearOverridePartKeys)},
        {0xb934c0, SlotOf(&Obj::ClearAllPartKeys)},
        {0xb93700, SlotOf(&Obj::ResetPetBodyOptions)},
        {0xb95470, SlotOf(&Obj::WriteToPropertySet)},
        {0xba0580, SlotOf(&Obj::ReadFromPropertySet)},
        {0xb94aa0, SlotOf(&Obj::LoadSkeletonModel)},
        {0xb94cf0, SlotOf(&Obj::SelectDefaultSkeleton)},
        {0xba76e0, SlotOf(&Obj::ApplyParts)},
        {0xba6f90, SlotOf(&Obj::ApplyFitnessMorphs)},
        {0xba73e0, SlotOf(&Obj::ApplyDefaultParts)},
        {0xb9c8c0, SlotOf(&Obj::BuildPartModels)},
        {0xba6520, SlotOf(&Obj::SavePartModels)},
        {0xb9be40, SlotOf(&Obj::MergeFrom)},
        {0xba70d0, SlotOf(&Obj::SelectSkinToneParts)},
        {0xba9da0, SlotOf(&Obj::AttachSkin)},
        {0xb9d780, SlotOf(&Obj::RandomizeMissing)},
        {0xba3e40, SlotOf(&Obj::SaveFaceSkins)},
        {0xb9ac90, SlotOf(&Obj::MakeForAge)},
        {0xb9aaa0, SlotOf(&Obj::ArePartsAvailable)},
        {0xba6930, SlotOf(&Obj::SetKeepSkins)},
        {0xba6970, SlotOf(&Obj::SetKeptSkinsModel)},
        {0xb9c110, SlotOf(&Obj::PreloadParts)},
        {0xb93810, SlotOf(&Obj::CopyKeptSkinsFrom)},
        {0xba3490, SlotOf(&Obj::PreloadPartTextures)},
        {0xb93300, SlotOf(&Obj::UndoSkins)},
        {0xba3280, SlotOf(&Obj::VisitSkeletonNodes)},
        {0xba6f00, SlotOf(&Obj::SetContentGroup)},
        {0xba6b50, SlotOf(&Obj::SetPartValues)},
        {0xba6a20, SlotOf(&Obj::SetPartFlags)},
        {0xb93690, SlotOf(&Obj::ClearVariantCache)},
        {0xb99960, SlotOf(&Obj::GetPartVariant)},
        {0xb950e0, SlotOf(&Obj::ReplaceUnsuitableParts)},
        {0xb98af0, SlotOf(&Obj::ApplyMeshOverlays)},
    };
    static_assert(std::size(kSlots) == kOutfitSlots);
    void *const *const game = shape::GameVTable(Obj::kVTable);
    for (uint32_t slot = 0; slot < kOutfitSlots; ++slot) {
        ++ctx.cases;
        if (kSlots[slot].slot != slot) ctx.Fail("slot %u: our member is in slot %u", slot, kSlots[slot].slot);
        if (game[slot] != GameAddress<void>(kSlots[slot].rva)) ctx.Fail("slot %u: the game's is not 0x%x", slot, kSlots[slot].rva);
    }
}

// ---- making and destroying ----

DIFF_TEST(cTSSimOutfitData_Constructor, 0xb922d0)
{
    using Fn = void *(__thiscall *)(void *);
    const auto ours = [](void *memory, void *) -> void * { return ::new (memory) Obj; };
    void *(__fastcall *const construct)(void *, void *) = ours;
    CheckFunction<Fn>(ctx, "constructor", 0xb922d0, reinterpret_cast<Fn>(construct), 20, [&ctx](Rng &rng, Fn make, bool original) {
        alignas(8) uint8_t memory[sizeof(Obj) + 16];
        for (uint8_t &byte : memory) byte = uint8_t(rng()); // the bytes it leaves alone stay
        difftest::AllocationCounter counter;
        Ev(make(memory) == memory);
        counter.Stop();
        Ev(uint32_t(counter.Blocks()));
        CheckTables(ctx, "constructor", memory, original);
        Obj &outfit = *reinterpret_cast<Obj *>(memory);
        LogMembers(outfit);
        for (size_t i = sizeof(Obj); i < sizeof(memory); ++i) Ev(memory[i]);
        outfit.mVariantCache[1] = 2; // its maps are maps
        outfit.mPartKeys[1] = RandomKeys(rng, 3);
        LogMembers(outfit);
        outfit.Obj::~Obj();
    });
}

DIFF_TEST(cTSSimOutfitData_ResetPartValues, 0xba6a60)
{
    Check<void(__thiscall *)(void *)>(ctx, "ResetPartValues", 0xba6a60, Body(&Obj::ResetPartValues), 50, [](Rng &rng, auto call) {
        Outfit outfit(1, rng);
        if (rng() % 2) outfit.Record(110, "dd");
        if (rng() % 2) outfit.Record(111, "db");
        call(outfit);
        outfit.Capture();
    });
}

namespace {

constexpr unsigned kModel = 2, kOldModel = 3, kSource = 4;

void FillKept(Obj &outfit, Rng &rng, uint32_t count)
{
    for (; count != 0; --count) {
        const Key key = SomeKey(1 + rng() % 7);
        nTSCASCore::KeptSkin &kept = outfit.mKeptSkins[{key.type, key.group, key.instance, key.resource}];
        kept.mModel = &F(kModel);
        kept.mSkin = gSkins[rng() % gSkins.size()];
        kept.mTakenOffAt = rng() & 0x3fffffff;
        kept.mExtensions.clear();
        for (uint32_t n = rng() % 3; n != 0; --n)
            kept.mExtensions.push_back({reinterpret_cast<nGZSceneGraph::cIObjectGraphNode *>(&F(kModel)),
                                        cRZAutoRefCount<nGZSceneGraph::cIExtension>(reinterpret_cast<nGZSceneGraph::cIExtension *>(&F(kSource)))});
    }
}
void LogKept(const Obj &outfit) { Ev(0x4e97), LogKeptSkins(outfit.mKeptSkins, false, 1, 0); }

nTSCASCore::OutfitNameVector RandomNames(Rng &rng)
{
    nTSCASCore::OutfitNameVector names;
    for (uint32_t n = rng() % 4; n != 0; --n) names.emplace_back(RandomText(rng).c_str());
    return names;
}
nTSCASCore::CoatLayerVector RandomLayers(Rng &rng)
{
    nTSCASCore::CoatLayerVector layers;
    for (uint32_t n = rng() % 4; n != 0; --n)
        layers.push_back({cRZString(RandomText(rng).c_str()), cRZString(RandomText(rng).c_str()), rng()});
    return layers;
}

// Something in everything an outfit owns.
void FillOwned(Obj &outfit, Rng &rng)
{
    for (uint32_t n = rng() % 4; n != 0; --n) {
        outfit.mMannequinTextures[rng()] = RandomText(rng).c_str();
        outfit.mVariantCache[rng()] = 1;
        outfit.mPartKeys[rng()] = RandomKeys(rng, 3);
        outfit.mOverridePartKeys[rng()] = RandomKeys(rng, 3);
    }
    outfit.mCoatLayers = RandomLayers(rng);
    outfit.mPsdNames = RandomNames(rng);
    outfit.mPbdNames = RandomNames(rng);
    outfit.mPaccNames = RandomNames(rng);
    outfit.mCoatShapeMod.mName = RandomText(rng).c_str();
    if (rng() % 4) outfit.mKeptSkinsModel = reinterpret_cast<cIGZUnknown *>(&F(kModel));
    FillKept(outfit, rng, rng() % 5);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_Destructor, 0xb928f0)
{
    using Fn = void(__thiscall *)(void *);
    void(__fastcall *const destroy)(void *, void *) = [](void *outfit, void *) { static_cast<Obj *>(outfit)->cTSSimOutfitData::~cTSSimOutfitData(); };
    CheckFunction<Fn>(ctx, "destructor", 0xb928f0, reinterpret_cast<Fn>(destroy), 300, [](Rng &rng, Fn end, bool) {
        QuietRefs();
        MakeSkins(3);
        alignas(8) uint8_t memory[sizeof(Obj)];
        difftest::AllocationCounter counter;
        Obj *const outfit = ::new (memory) Obj;
        FillOwned(*outfit, rng);
        end(outfit);
        counter.Stop();
        Ev(uint32_t(counter.Blocks()));
        if (counter.Blocks() != 0) Ev(0xbad);
        LogRefs();
        DropSkins();
    });
}

DIFF_TEST(cTSSimOutfitData_Release, 0xba2e50)
{
    Check<uint32_t(__thiscall *)(void *)>(ctx, "Release", 0xba2e50, Body(&Obj::Release), 300, [](Rng &rng, auto call) {
        QuietRefs();
        MakeSkins(3);
        shape::DeleteRecorder deletes;
        Obj *const outfit = new Obj;
        FillOwned(*outfit, rng);
        const uint32_t count = rng() % 4;
        outfit->mRefCount = count;
        deletes.Begin();
        Ev(call.fn(outfit));
        deletes.End();
        Ev(deletes.Deleted(outfit));
        if (deletes.Deleted(outfit)) {
            Ev(deletes.At(deletes.Count() - 1).block == outfit); // the outfit itself last
            Ev(deletes.At(deletes.Count() - 1).size);
        } else {
            Ev(outfit->mRefCount);
            delete outfit;
        }
        deletes.Release();
        LogRefs();
        DropSkins();
    });
}

DIFF_TEST(cTSSimOutfitData_Create, 0xb98ce0)
{
    heappoison::Scope poison(ctx, 0xcd); // the bytes the constructor leaves alone
    using Fn = Obj *(__cdecl *)();
    CheckFunction<Fn>(ctx, "Create", 0xb98ce0, &Obj::Create, 3, [&ctx](Rng &, Fn create, bool original) {
        difftest::AllocationCounter counter;
        Obj *const outfit = create();
        counter.Stop();
        Ev(uint32_t(counter.Blocks()));
        Ev(uint32_t(counter.Bytes()));
        CheckTables(ctx, "Create", outfit, original);
        LogMembers(*outfit);
        Ev(outfit->AddRef());
        Ev(outfit->Release()); // the last reference: the outfit goes
    });
}

// ---- the slots of the +4 and +8 faces, through both tables ----

DIFF_TEST(cTSSimOutfitData_OtherFaces, 0xb9d6f0)
{
    using Call0 = uint32_t(__thiscall *)(void *);
    using Call1 = uint32_t(__thiscall *)(void *, void *);
    using Query = uint8_t(__thiscall *)(void *, uint32_t, void **);
    svcfx::AllocatorScope allocator;
    for (uint32_t face : {1u, 2u}) {
        svcfx::Blob logs[2];
        for (int side = 0; side < 2; ++side) {
            svcfx::ResetAll();
            void *const *const table = side == 0 ? shape::GameVTable(kFaceTables[face]) : OurFaces().face[face];
            Obj outfit;
            outfit.mProductUnresolved = false;
            outfit.mProduct = 0x1234;
            void *const self = shape::SelfAt<Call0>(&outfit, 4 * face);
            void *out = nullptr;
            for (uint32_t iid : {1u, 0xac598eacu, 0x51f85085u, 0xb1096a8cu, 2u}) {
                Ev(reinterpret_cast<Query>(table[0])(self, iid, &out));
                Ev(Word(out) - Word(&outfit));
            }
            Ev(reinterpret_cast<Call0>(table[1])(self));
            Ev(reinterpret_cast<Call0>(table[2])(self));
            Ev(outfit.mRefCount);
            if (face == 1) {
                Ev(reinterpret_cast<Call0>(table[3])(self) & 0xffff); // GetProduct
            } else {
                Ev(reinterpret_cast<Call1>(table[3])(self, &out) & 0xff); // Describe
                Ev(reinterpret_cast<Call1>(table[4])(self, &out) & 0xff); // DescribeMore
            }
            LogMembers(outfit);
            logs[side] = svcfx::gEv;
        }
        svcfx::Same(ctx, logs[0], logs[1], "other face", face);
    }
}

// ---- the slots that read or write one member, through both tables ----

DIFF_TEST(cTSSimOutfitData_MemberSlots, 0xba6920)
{
    enum Kind { kValue, kFloat, kMember, kKey, kObject, kSetValue, kSetKey };
    const struct {
        uint32_t slot;
        Kind kind;
    } kSlots[] = {
        {1, kValue}, {3, kKey}, {5, kValue}, {6, kValue}, {7, kValue}, {11, kValue}, {17, kMember}, {21, kValue}, {22, kValue},
        {23, kValue}, {25, kValue}, {27, kFloat}, {28, kMember}, {29, kMember}, {30, kMember}, {31, kMember}, {33, kValue},
        {34, kMember}, {35, kMember}, {36, kMember}, {37, kMember}, {38, kMember}, {39, kMember}, {40, kValue}, {41, kValue},
        {45, kObject}, {50, kSetValue}, {51, kSetValue}, {60, kSetValue}, {66, kSetKey}, {67, kSetValue}, {68, kSetValue},
        {69, kSetValue},
    };
    svcfx::AllocatorScope allocator;
    for (const auto &entry : kSlots) {
        for (uint32_t seed = 0; seed < 20; ++seed) {
            svcfx::Blob logs[2];
            for (int side = 0; side < 2; ++side) {
                svcfx::ResetAll();
                Rng rng(seed * 7919 + entry.slot);
                Outfit outfit(1, rng);
                outfit->mStretch = float(rng() % 1000) / 7.0f;
                if (rng() % 2) outfit->mKeptSkinsModel = reinterpret_cast<cIGZUnknown *>(&F(kModel));
                void *const code = side == 0 ? shape::GameVTable(Obj::kVTable)[entry.slot] : OurFaces().face[0][entry.slot];
                const auto ask = [&] { return reinterpret_cast<uint32_t(__thiscall *)(void *)>(code)(outfit.bytes); };
                const auto tell = [&](uint32_t word) { reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(code)(outfit.bytes, word); };
                Key key = RandomKey(rng);
                switch (entry.kind) {
                case kValue: Ev(ask()); break;
                case kFloat: Ev(Bits(reinterpret_cast<float(__thiscall *)(void *)>(code)(outfit.bytes))); break;
                case kMember: Ev(ask() - Word(outfit.bytes)); break;
                case kObject: Ev(svcfx::Norm(ask())); break;
                case kKey:
                    Ev(reinterpret_cast<Key *(__thiscall *)(void *, Key *)>(code)(outfit.bytes, &key) == &key);
                    LogKey(&key);
                    break;
                case kSetValue: tell(rng()); break;
                case kSetKey: tell(Word(&key)); break;
                }
                outfit.Capture();
                logs[side] = svcfx::gEv;
            }
            svcfx::Same(ctx, logs[0], logs[1], "member slot", entry.slot);
        }
    }
}

// ---- the slots that replace a whole member ----

DIFF_TEST(cTSSimOutfitData_SetSkinTone, 0xba6ea0)
{
    Check<void(__thiscall *)(void *, const Key *)>(ctx, "SetSkinTone", 0xba6ea0, Body(&Obj::SetSkinTone), 1000, [](Rng &rng, auto call) {
        QuietRefs();
        MakeSkins(3);
        Outfit outfit(1, rng);
        FillKept(*outfit, rng, rng() % 5);
        Key key = rng() % 2 ? outfit->mSkinTone : RandomKey(rng);
        if (rng() % 2) (&key.type)[rng() % 4] ^= 1;
        call(outfit, &key);
        LogKept(*outfit);
        outfit.Capture();
        outfit->mKeptSkins.clear();
        LogRefs();
        DropSkins();
    });
}

namespace {

// `list`: the member set. The outfit is emptied inside the count: whatever room a list kept goes with it.
template <class List, class MakeList>
void CheckSetList(difftest::Context &ctx, const char *name, uint32_t rva, void *ours, List Obj::*list, MakeList makeList)
{
    using Fn = void(__thiscall *)(void *, const List *);
    CheckFunction<Fn>(ctx, name, rva, reinterpret_cast<Fn>(ours), 1000, [list, makeList](Rng &rng, Fn set, bool) {
        Outfit outfit(1, rng);
        const List given = makeList(rng);
        const bool itself = rng() % 8 == 0;
        difftest::AllocationCounter counter;
        (*outfit).*list = makeList(rng);
        set(outfit.bytes, itself ? &((*outfit).*list) : &given);
        {
            const difftest::NotCounted logging;
            outfit.Capture();
        }
        List().swap((*outfit).*list);
        counter.Stop();
        Ev(uint32_t(counter.Blocks()));
        if (counter.Blocks() != 0) Ev(0xbad);
    });
}

} // namespace

DIFF_TEST(cTSSimOutfitData_SetCoatLayers, 0xba6d60)
{
    CheckSetList(ctx, "SetCoatLayers", 0xba6d60, Body(&Obj::SetCoatLayers), &Obj::mCoatLayers, &RandomLayers);
}
DIFF_TEST(cTSSimOutfitData_SetPsdNames, 0xba6de0)
{
    CheckSetList(ctx, "SetPsdNames", 0xba6de0, Body(&Obj::SetPsdNames), &Obj::mPsdNames, &RandomNames);
}
DIFF_TEST(cTSSimOutfitData_SetPbdNames, 0xba6cd0)
{
    CheckSetList(ctx, "SetPbdNames", 0xba6cd0, Body(&Obj::SetPbdNames), &Obj::mPbdNames, &RandomNames);
}
DIFF_TEST(cTSSimOutfitData_SetPaccNames, 0xba6ca0)
{
    CheckSetList(ctx, "SetPaccNames", 0xba6ca0, Body(&Obj::SetPaccNames), &Obj::mPaccNames, &RandomNames);
}

DIFF_TEST(cTSSimOutfitData_SetKeepSkins, 0xba6930)
{
    Check<void(__thiscall *)(void *, uint32_t)>(ctx, "SetKeepSkins", 0xba6930, Body(&Obj::SetKeepSkins), 200, [](Rng &rng, auto call) {
        QuietRefs();
        MakeSkins(3);
        Outfit outfit(1, rng);
        FillKept(*outfit, rng, rng() % 5);
        static const uint32_t kFlags[] = {0, 1, 0x100, 0xff01};
        call(outfit, kFlags[rng() % 4]);
        LogKept(*outfit);
        outfit.Capture();
        outfit->mKeptSkins.clear();
        LogRefs();
        DropSkins();
    });
}

DIFF_TEST(cTSSimOutfitData_SetKeptSkinsModel, 0xba6970)
{
    Check<void(__thiscall *)(void *, void *)>(ctx, "SetKeptSkinsModel", 0xba6970, Body(&Obj::SetKeptSkinsModel), 300, [](Rng &rng, auto call) {
        QuietRefs(kSource, 1); // the calls on the models are logged: the new one is counted first
        MakeSkins(3);
        Outfit outfit(1, rng);
        const auto someModel = [&rng]() -> svcfx::Obj * { return rng() % 3 ? &F(kModel + rng() % 2) : nullptr; };
        outfit->mKeptSkinsModel = reinterpret_cast<cIGZUnknown *>(someModel());
        FillKept(*outfit, rng, rng() % 5);
        call(outfit, someModel());
        LogKept(*outfit);
        outfit.Capture();
        outfit->mKeptSkins.clear();
        LogRefs();
        DropSkins();
    });
}

DIFF_TEST(cTSSimOutfitData_CopyKeptSkinsFrom, 0xb93810)
{
    Check<void(__thiscall *)(void *, void *)>(ctx, "CopyKeptSkinsFrom", 0xb93810, Body(&Obj::CopyKeptSkinsFrom), 500, [](Rng &rng, auto call) {
        QuietRefs();
        MakeSkins(3);
        Outfit outfit(1, rng), source(2, rng);
        FillKept(*outfit, rng, rng() % 5);
        FillKept(*source, rng, rng() % 5);
        static Outfit *answer; // what the source is as our class: another outfit, the same one or none
        answer = rng() % 6 == 0 ? nullptr : rng() % 6 ? &source : &outfit;
        F(kOldModel).Set(0, "dx", 0, [](svcfx::Obj *, uint32_t *args) -> uint32_t {
            if (!answer) return 0x5a5a5a00;
            ++(*answer)->mRefCount;
            return Give(args[1], answer->bytes), 0x5a5a5a01;
        });
        outfit->mRefCount = source->mRefCount = 5; // Release never ends them
        call(outfit, &F(kOldModel));
        LogKept(*outfit);
        LogKept(*source);
        outfit.Capture();
        source.Capture();
        outfit->mKeptSkins.clear();
        source->mKeptSkins.clear();
        LogRefs();
        DropSkins();
    });
}
