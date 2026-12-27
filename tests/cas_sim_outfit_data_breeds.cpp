// Differential tests for the pet breeds installed with the game (src/cas/cTSSimOutfitDataBreeds.h): FindBreedOutfits
// 0xb5df00, GetBreedBin 0xb5dea0, GetBreedBinKey 0xb5e0a0, CreatePetBin 0xb5ca30 and cBreedFilter::Accept 0xb5e830 (the world:
// tests/cas_sim_outfit_data_fixture.h).
//
// Services, bins, fragments, packages and outfits are fakes. The filter FindBreedOutfits hands to the catalog is the image's
// on one side and ours on the other: the fake catalog compares what it accepts.
//
// Narrowed:
// - How often outfits, bins and packages are counted up and down while held is not compared, only what is left at the end: no
//   caller sees more (FindBreedOutfits 0xb5e035 and 0xb5e05a, Accept 0xb5e8d6, CreatePetBin 0xb5cc05).
// - The bool results are compared by al, the part of eax the originals set (FindBreedOutfits 0xb5e08e, GetBreedBin
//   0xb5deaf and 0xb5dede, CreatePetBin 0xb5cc8b, Accept 0xb5e8d9 and 0xb5e8f1).
#include "cas_sim_outfit_data_fixture.h"
#include "code_patch.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "cas/cTSBinCatalog.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSSimOutfitDataBreeds.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"

namespace {

using namespace outfitfx;
using nTSCASCore::BinList;
using nTSCASCore::BinRef;
using nTSCASCore::cBreedFilter;
using nTSCASCore::cITSBinInfo;
using nTSCASCore::OutfitList;
using Fake = svcfx::Obj;

constexpr uint32_t kPersistCell = 0x10faf6c, kBinCatalogCell = 0x10faf78;
constexpr unsigned kPersist = 0, kBinCatalog = 1, kBin = 2, kCom = 3, kPackage = 4, kSegment = 5;
constexpr unsigned kFragments = 6, kFragmentCount = 6, kOutfits = 12, kOutfitCount = 4;

Key gFragmentKeys[kFragmentCount];

// The fragments, some with the same key and some of another type than an outfit's; and the outfits.
void SetFragments(Rng &rng)
{
    for (unsigned i = 0; i < kFragmentCount; ++i) {
        gFragmentKeys[i] = SomeKey(rng() % 5);
        gFragmentKeys[i].type = rng() % 5 ? Obj::kClassId : Obj::kClassId + 1;
        Answer<21>(kFragments + i, &gFragmentKeys[i]);
    }
    for (unsigned i = 0; i < kOutfitCount; ++i) {
        Answer<22>(kOutfits + i, 1u << rng() % 7);
        Answer<23>(kOutfits + i, 1 + rng() % 3);
        Answer<24>(kOutfits + i, 1u << rng() % 4);
    }
}
uint32_t GiveOutfit(Fake *, uint32_t *args)
{
    LogKey(Pointer<const Key>(args[0]));
    Ev(*Pointer<uint32_t>(args[2]));
    return OneIn(5) ? Al(false) : (GiveFake(args[2], kOutfits + gRng() % kOutfitCount), Al(true));
}
uint32_t SomeMask(Rng &rng) { return rng() % 4 ? 0xff : rng(); }

} // namespace

DIFF_TEST(cBreedFilter_Accept, 0xb5e830)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    using Fn = bool(__thiscall *)(void *, void *);
    const auto ours = reinterpret_cast<Fn>(&nTSCASCore::cBreedFilterAdapters::Accept);
    CheckFunction<Fn>(ctx, "cBreedFilter::Accept", 0xb5e830, ours, 3000, [](Rng &rng, Fn accept, bool) {
        gRng.seed(rng());
        QuietRefs();
        SetFragments(rng);
        F(kPersist).Set(5, "xdxdd", 0, &GiveOutfit);
        cBreedFilter filter(SomeMask(rng), SomeMask(rng), SomeMask(rng));
        for (uint32_t n = 1 + rng() % 8; n != 0; --n) Ev(accept(&filter, &F(kFragments + rng() % kFragmentCount)));
        LogRefs();
    });
}

namespace {

bool __cdecl StandGetBreedBin(cITSBinInfo **out)
{
    Ev(0xdea0);
    Ev(Word(*out));
    return !OneIn(6) && GiveFake(Word(out), kBin);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_FindBreedOutfits, 0xb5df00)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    globals.Set(kBinCatalogCell, &F(kBinCatalog));
    shape::StandIn getBin{0xb5dea0, &nTSCASCore::GetBreedBin, &StandGetBreedBin};
    using Fn = bool(__cdecl *)(uint32_t, uint32_t, uint32_t, OutfitList *);
    CheckFunction<Fn>(ctx, "FindBreedOutfits", 0xb5df00, &nTSCASCore::FindBreedOutfits, 3000, [](Rng &rng, Fn find, bool) {
        gRng.seed(rng());
        QuietRefs();
        SetFragments(rng);
        F(kPersist).Set(5, "xdxdd", 0, &GiveOutfit);
        F(kBinCatalog).Set(32, "pxx", 0, [](Fake *, uint32_t *args) -> uint32_t {
            auto &fragments = *Pointer<BinList>(args[1]);
            auto *const filter = Pointer<nTSCASCore::cITSSimFragmentFilter>(args[2]);
            Ev(uint32_t(fragments.size()));
            for (uint32_t n = gRng() % 7; n != 0; --n) {
                auto *const fragment = reinterpret_cast<cIGZUnknown *>(&F(kFragments + gRng() % kFragmentCount));
                const bool accepted = filter->Accept(fragment);
                Ev(accepted);
                if (accepted || OneIn(3)) fragments.push_back(BinRef(fragment));
            }
            return 0;
        });
        OutfitList outfits;
        for (uint32_t n = rng() % 3; n != 0; --n)
            outfits.emplace_back(reinterpret_cast<nTSCASCore::cITSSimOutfitData *>(&F(kOutfits + rng() % kOutfitCount)));
        Ev(find(SomeMask(rng), SomeMask(rng), SomeMask(rng), &outfits));
        Ev(uint32_t(outfits.size()));
        for (const auto &outfit : outfits) Ev(svcfx::Norm(Word(outfit.Get())));
        outfits.clear();
        LogRefs();
    });
}

namespace {

bool __cdecl StandCreatePetBin(const Key &key, bool ofBreeds, cITSBinInfo **out)
{
    Ev(0xca30), LogKey(&key), Ev(ofBreeds), Ev(Word(*out));
    return OneIn(2) && GiveFake(Word(out), kBin);
}

} // namespace

DIFF_TEST(cTSSimOutfitData_GetBreedBin, 0xb5dea0)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    shape::StandIn create{0xb5ca30, &nTSCASCore::CreatePetBin, &StandCreatePetBin};
    using Fn = bool(__cdecl *)(cITSBinInfo **);
    CheckFunction<Fn>(ctx, "GetBreedBin", 0xb5dea0, &nTSCASCore::GetBreedBin, 200, [](Rng &rng, Fn get, bool) {
        gRng.seed(rng());
        QuietRefs();
        // Without a persist system: the cell is empty and nobody answers for it.
        *GameAddress<void *>(kPersistCell) = rng() % 8 ? &F(kPersist) : nullptr;
        F(kPersist).Set(5, "xdxdd", 0, [](Fake *, uint32_t *args) -> uint32_t {
            LogKey(Pointer<const Key>(args[0]));
            return OneIn(2) ? Al(false) : (GiveFake(args[2], kBin), Al(true));
        });
        cITSBinInfo *bin = nullptr;
        Ev(get(&bin));
        Ev(svcfx::Norm(Word(bin)));
        LogRefs();
    });
}

DIFF_TEST(cTSSimOutfitData_GetBreedBinKey, 0xb5e0a0)
{
    using Fn = Key *(__cdecl *)(Key *);
    const auto ours = reinterpret_cast<Fn>(&nTSCASCore::GetBreedBinKey);
    CheckFunction<Fn>(ctx, "GetBreedBinKey", 0xb5e0a0, ours, 1, [](Rng &, Fn get, bool) {
        Key key = SomeKey(1);
        Ev(get(&key) == &key);
        LogKey(&key);
    });
}

namespace {

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&F(kCom)); }
bool __cdecl StandGetOption(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    for (uint32_t word : {0x0c00u, id, a, b, uint32_t(mask)}) Ev(word);
    LogText(out->ToChar());
    if (OneIn(5)) return false;
    out->FromChar(RandomText(gRng).c_str());
    return true;
}
uint8_t __cdecl StandEnsureDirectory(cRZString *path)
{
    Ev(0x5031), LogText(path->ToChar());
    return uint8_t(OneIn(2));
}

} // namespace

DIFF_TEST(cTSSimOutfitData_CreatePetBin, 0xb5ca30)
{
    svcfx::Globals globals;
    globals.Set(kPersistCell, &F(kPersist));
    globals.Set(kBinCatalogCell, &F(kBinCatalog));
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn option{0x1d0c00, &appinit::GetAppOptionText, &StandGetOption};
    shape::StandIn ensure{0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory};
    using Fn = bool(__cdecl *)(const Key &, bool, cITSBinInfo **);
    CheckFunction<Fn>(ctx, "CreatePetBin", 0xb5ca30, &nTSCASCore::CreatePetBin, 1000, [](Rng &rng, Fn create, bool) {
        gRng.seed(rng());
        QuietRefs();
        F(kPersist).Set(21, "dxdxxdd", 0, [](Fake *, uint32_t *args) -> uint32_t { // OpenSegmentFromValues
            Ev(*Pointer<uint32_t>(args[1]));
            LogText(Pointer<const char>(args[3])), LogText(Pointer<const char>(args[4]));
            return OneIn(6) ? Al(false) : (GiveFake(args[1], kPackage), Al(true));
        });
        Answer<3>(kPackage, &F(kSegment));
        F(kSegment).Set(10, "");
        F(kBinCatalog).Set(4, "px", 0, [](Fake *, uint32_t *args) -> uint32_t { return Ev(args[1] & 0xff), Al(OneIn(2)); });
        F(kBinCatalog).Set(8, "pp", 0, [](Fake *, uint32_t *) -> uint32_t { return Al(OneIn(2)); });
        F(kCom).Set(3, "ddx", 0, [](Fake *, uint32_t *args) -> uint32_t {
            Ev(*Pointer<uint32_t>(args[2]));
            if (OneIn(6)) return Al(false);
            if (!OneIn(6)) GiveFake(args[2], kBin);
            return Al(true);
        });
        F(kBin).Set(4, "x", 0, [](Fake *, uint32_t *args) -> uint32_t { return LogKey(Pointer<const Key>(args[0])), 0; });
        F(kBin).Set(13, "d");
        F(kBin).Set(26, "d");
        const Key key = RandomKey(rng);
        cITSBinInfo *bin = nullptr;
        Ev(create(key, rng() % 2 != 0, &bin));
        Ev(svcfx::Norm(Word(bin)));
        LogRefs();
    });
}
