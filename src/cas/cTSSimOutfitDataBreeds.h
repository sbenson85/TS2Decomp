#pragma once
// The pet breeds installed with the game: outfits, kept in a bin of Create-a-Sim's collections (cas/cTSBinCatalog.h).
// Free functions of the game, all __cdecl. RVAs are 1.18.0.187.
#include "cas/CASFragmentFilters.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSSimOutfitData.h"
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cRZAutoRefCount.h"

#include <cstdint>
#include <vector>

namespace nTSCASCore {

using OutfitList = std::vector<cRZAutoRefCount<cITSSimOutfitData>, GZServiceAllocator<cRZAutoRefCount<cITSSimOutfitData>>>;
static_assert(sizeof(OutfitList) == 0xc, "MSVC 14.40 vector");

// cBreedFilter (RTTI name, in an anonymous namespace of the game's; vtable 0xe87d2c): the fragments that hold an outfit for
// one of the ages, genders and species, each outfit once. The deleting destructor 0xb5b640 is shared.
class cBreedFilter : public cTSSimFragmentFilterBase {
public:
    cBreedFilter(uint32_t ages, uint32_t genders, uint32_t species);
    bool Accept(cIGZUnknown *fragment) override; // slot 3, 0xb5e830

private:
    uint32_t mAges;                        // +0x14
    uint32_t mGenders;                     // +0x18
    uint32_t mSpecies;                     // +0x1c
    ifaces::cITSPersistSystem *mPersist;   // +0x20
};
static_assert(sizeof(cBreedFilter) == 0x24, "cBreedFilter size");

// 0xb5df00: the outfits of the breeds for a pet of these ages, genders and species, in place of what `out` holds. False
// without a bin of breeds.
__declspec(noinline) bool __cdecl FindBreedOutfits(uint32_t ages, uint32_t genders, uint32_t species, OutfitList *out);

// 0xb5dea0: the bin of the breeds, made when there is none yet.
__declspec(noinline) bool __cdecl GetBreedBin(cITSBinInfo **out);

// 0xb5e0a0: its key.
__declspec(noinline) cGZPersistResourceKey __cdecl GetBreedBinKey();

// 0xb5ca30: makes a bin with that key, of breeds or of coats, in a package of its own, and adds both to the catalog.
__declspec(noinline) bool __cdecl CreatePetBin(const cGZPersistResourceKey &key, bool ofBreeds, cITSBinInfo **out);

// The entry point of the hook at 0xb5e830: `this` in ecx, the dummy edx, the argument.
struct cBreedFilterAdapters {
    static bool __fastcall Accept(cBreedFilter *self, void *, cIGZUnknown *fragment);
};

} // namespace nTSCASCore
