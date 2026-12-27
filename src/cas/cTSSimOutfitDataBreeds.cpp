// The pet breeds installed with the game (cas/cTSSimOutfitDataBreeds.h).
#include "cas/cTSSimOutfitDataBreeds.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "cas/OutfitHelpers.h"
#include "cas/cTSBinCatalog.h"
#include "cas/cTSSimFragment.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"
#include "ts/cTSPersistDBSegmentT.h"

namespace nTSCASCore {

namespace {

constexpr uint32_t kBinInfoType = 0x6c4f359d; // the resource's type and class
constexpr uint32_t kBreedBinGroup = 0xff89b128;

// The options that say where the packages of the pets' bins are.
constexpr uint32_t kBreedFolderOption = 0xf1803568;
constexpr uint32_t kCoatFolderOption = 0x3188384d;

constexpr uint32_t kBinFlags = 0xf;

// The catalogue hands its fragments out as cIGZUnknown.
const cGZPersistResourceKey *OutfitKeyOf(cIGZUnknown *fragment)
{
    return &static_cast<cITSSimFragment *>(fragment)->GetObjectKey();
}

ifaces::cITSPersistSystem *BinPersistSystem()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}
cITSBinCatalog *BinCatalog()
{
    return CachedService<cITSBinCatalog, ts2_rva_10faf78, cTSBinCatalog::kServiceId, cTSBinCatalog::kIid>();
}

} // namespace

// ---- cBreedFilter ----

cBreedFilter::cBreedFilter(uint32_t ages, uint32_t genders, uint32_t species)
    : cTSSimFragmentFilterBase(true), mAges(ages), mGenders(genders), mSpecies(species), mPersist(BinPersistSystem())
{
}

bool cBreedFilter::Accept(cIGZUnknown *fragment)
{
    const cGZPersistResourceKey *const key = OutfitKeyOf(fragment);
    if (key->type != cTSSimOutfitData::kClassId || SeenBefore(AsSkinKey(key))) return false;
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    return GetResource(mPersist, key, cITSSimOutfitData::kInterfaceId, outfit) && (outfit->GetSpecies() & mSpecies) &&
           (outfit->GetAges() & mAges) && (outfit->GetGenders() & mGenders);
}

bool __fastcall cBreedFilterAdapters::Accept(cBreedFilter *self, void *, cIGZUnknown *fragment)
{
    [[msvc::forceinline_calls]] return self->cBreedFilter::Accept(fragment);
}

// ---- the bin ----

cGZPersistResourceKey __cdecl GetBreedBinKey() { return {kBinInfoType, kBreedBinGroup, kBinGamePetBreed, 0}; }

bool __cdecl CreatePetBin(const cGZPersistResourceKey &key, bool ofBreeds, cITSBinInfo **out)
{
    ifaces::cITSPersistSystem *const persist = BinPersistSystem();
    cRZString folder;
    appinit::GetAppOptionText(ofBreeds ? kBreedFolderOption : kCoatFolderOption, &folder, 1, 0, -1);
    folders::EnsureDirectory(&folder);

    const cRZString fileName(ofBreeds ? "petbreedbin" : "petcoatbin");
    cRZAutoRefCount<cITSPersistDBSegment> package;
    if (!persist->OpenSegmentFromValues(cITSPersistDBSegment::kIid, package.AsPPVoid(), 1, folder.ToChar(),
                                        fileName.ToChar(), 1, 1)) {
        return false;
    }
    BinCatalog()->AddSource(package->GetPersistDBSegment(), false);

    if (!GZCOM()->GetClassObject(kBinInfoType, cITSBinInfo::kInterfaceId, out) || !*out) return false;
    (*out)->SetKey(key);
    (*out)->SetTypeMask(ofBreeds ? kBinGamePetBreed : kBinGamePetCoat);
    (*out)->SetFlags(kBinFlags);
    BinCatalog()->AddBin(*out, package->GetPersistDBSegment());
    static_cast<cIGZPersistDBSegment *>(package->GetPersistDBSegment())->Flush();
    return true;
}

bool __cdecl GetBreedBin(cITSBinInfo **out)
{
    ifaces::cITSPersistSystem *const persist = BinPersistSystem();
    if (!persist) return false;
    const cGZPersistResourceKey key = GetBreedBinKey();
    void *stored = nullptr;
    if (!persist->GetResource(AsKey16(&key), cITSBinInfo::kInterfaceId, &stored, 0, 0)) return CreatePetBin(key, true, out);
    *out = static_cast<cITSBinInfo *>(stored);
    return true;
}

// ---- the breeds ----

bool __cdecl FindBreedOutfits(uint32_t ages, uint32_t genders, uint32_t species, OutfitList *out)
{
    out->clear();
    cRZAutoRefCount<cITSBinInfo> bin;
    if (!GetBreedBin(bin.AsOut())) return false;

    BinList fragments;
    cBreedFilter filter(ages, genders, species);
    BinCatalog()->GetBinFragments(bin.Get(), &fragments, &filter);
    ifaces::cITSPersistSystem *const persist = BinPersistSystem();
    for (const BinRef &fragment : fragments) {
        cRZAutoRefCount<cITSSimOutfitData> outfit;
        GetResource(persist, OutfitKeyOf(fragment.Get()), cITSSimOutfitData::kInterfaceId, outfit);
        out->push_back(outfit);
    }
    return true;
}

} // namespace nTSCASCore
