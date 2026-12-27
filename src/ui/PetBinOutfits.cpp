// Saving the breed or the coat of a pet (src/ui/PetBinOutfits.h).
#include "ui/PetBinOutfits.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "cas/OutfitHelpers.h" // BodyPartSystem
#include "cas/cTSBinCatalog.h"
#include "cas/cTSSimFragment.h"
#include "cas/cTSSimOutfitDataBreeds.h" // CreatePetBin
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSCustomContentSupport.h" // BreedNamesKey
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSStringSet.h"
#include "ts/cTSTradeableRewardsService.h"
#include "ui/ClothingDialogShared.h" // PersistSystem
#include "ui/cTSUICASComponentBin.h" // CustomContentGroup

namespace pet_bin {

using namespace nTSCASCore;
using Key = cGZPersistResourceKey;
using PackageRef = cRZAutoRefCount<cITSPersistDBSegment>;

namespace {

constexpr uint32_t kFragmentType = 0x0c560f39; // the resource's type and class
constexpr uint32_t kFragmentIid = 0x0c560f33;
constexpr uint32_t kStringSetClass = 0xdb4cb0f9;

// The options that say where the packages are.
constexpr uint32_t kBreedFolderOption = 0xf1803568;
constexpr uint32_t kCoatFolderOption = 0x3188384d;

cIGZPersistDBSegment *SegmentOf(const PackageRef &package)
{
    return static_cast<cIGZPersistDBSegment *>(package->GetPersistDBSegment());
}

// The folder of the packages with such looks, which is there from then on.
cRZString FolderOf(SavedLook look)
{
    cRZString folder;
    appinit::GetAppOptionText(look == SavedLook::kBreed ? kBreedFolderOption : kCoatFolderOption, &folder, 1, 0, -1);
    folders::EnsureDirectory(&folder);
    return folder;
}

// A package named after `id`; null when it can't be made.
PackageRef CreatePackage(const cRZString &folder, uint32_t id)
{
    cRZString fileName;
    fileName.Sprintf("0x%08x", id);
    PackageRef package;
    if (!clothing::PersistSystem()->OpenSegmentFromValues(cITSPersistDBSegment::kIid, package.AsPPVoid(), 1, folder.ToChar(),
                                                          fileName.ToChar(), 1, 1)) {
        package.Assign(nullptr);
    }
    return package;
}

// A breed is the shape of the pet, which the body part system has as edited, and its coat.
void KeepBreed(cITSSimOutfitData *outfit)
{
    constexpr uint32_t kBreedParts = 0x3800;
    cITSCASBodyPartSystem *const body = BodyPartSystem();
    OutfitNameVector modifiers;
    body->ExportModifierTexts(&modifiers);
    outfit->SetPsdNames(modifiers);
    OutfitNameVector morphs;
    body->CollectNamesValue0B(&morphs);
    outfit->SetPbdNames(morphs);
    outfit->SetPaccNames({});
    outfit->SetValidParts(kBreedParts);
}

void KeepCoat(cITSSimOutfitData *outfit)
{
    constexpr uint32_t kCoatParts = 0x1000;
    outfit->SetPsdNames({});
    outfit->SetPbdNames({});
    outfit->SetPaccNames({});
    outfit->ResetPetBodyOptions();
    outfit->SetCoatFlags(1);
    outfit->SetCoatShapeMod({});
    outfit->SetValidParts(kCoatParts);
}

// The look of the pet, for grown pets of both genders, by this player.
cRZAutoRefCount<cITSSimOutfitData> CopyLook(const SaveRequest &request)
{
    constexpr uint32_t kBothGenders = 3;
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    GZCOM()->GetClassObject(clothing::kOutfitTypeId, clothing::kOutfitIid, outfit.AsPPVoid());
    outfit->SetValidParts(0xffffffff);
    outfit->CopyAllFrom(request.mPet);
    outfit->ClearAllPartKeys();
    outfit->SetGenders(kBothGenders);
    outfit->SetAges(kAgeAdult | kAgeElder);
    if (request.mAsEdited) {
        if (request.mLook == SavedLook::kBreed) KeepBreed(outfit.Get());
        else KeepCoat(outfit.Get());
    }
    Key creator{};
    GetCachedCommonSystem()->GetUserGuid(&creator.type);
    outfit->SetCreator(creator);
    return outfit;
}

// The bin a reward puts what is in the bin `key` into, when there is one.
Key GetRewardBinKey(const Key &key)
{
    using Service = cTSTradeableRewardsService;
    const cRZAutoRefCount<cITSTradeableRewardsService> rewards(
        CachedService<cITSTradeableRewardsService, ts2_rva_10faf90, Service::kServiceId, Service::kIid>());
    Key mapped{};
    return rewards && rewards->GetMappedKey(&key, &mapped) ? mapped : key;
}

} // namespace

Key GetCoatBinKey() { return {0x6c4f359d, 0xff89b156, 0x0ffe4000, 0}; }

bool SaveBreedName(cITSSimOutfitData *outfit, const cRZString &name, uint32_t group)
{
    constexpr uint32_t kNameString = 1;
    if (!outfit) return false;
    const Key key = custom_content::BreedNamesKey(group ? group : outfit->GetKey().group);
    cRZAutoRefCount<cITSStringSet> names;
    if (!static_cast<uint8_t>(clothing::PersistSystem()->GetResource(&key.type, cITSStringSet::kIid, names.AsPPVoid(), 0, 0))) {
        GZCOM()->GetClassObject(kStringSetClass, cITSStringSet::kIid, names.AsPPVoid());
        names->SetKey(&key.type);
    }
    names->SetString(&name, kNameString, -1);
    names->Commit();
    return true;
}

bool SavePetOutfit(const SaveRequest &request, cRZAutoRefCount<cITSBinInfo> &bin, Key *savedKey)
{
    if (!request.mPet || (request.mPet->GetSpecies() & kSpeciesHuman)) return false;
    const bool isBreed = request.mLook == SavedLook::kBreed;
    const cRZString folder = FolderOf(request.mLook);
    if (!bin) CreatePetBin(request.mBinKey, isBreed, bin.AsOut());
    if (!bin) return false;
    cRZAutoRefCount<cIGZPersistDBSegment> binPackage;
    static_cast<cIGZPersistResourceManager *>(clothing::PersistSystem()->GetResourceManager())
        ->FindSegmentWithKey(request.mBinKey, binPackage.AsOut());
    if (!binPackage) return false;

    uint32_t id;
    GZCOM()->CreateGuid(&id);
    const PackageRef package = CreatePackage(folder, id);
    if (!package || !BodyPartSystem()) return false;

    const cRZAutoRefCount<cITSSimOutfitData> outfit = CopyLook(request);
    const uint32_t packageGroup = package->GetSegmentGroup();
    const Key key{clothing::kOutfitTypeId, request.mAsReward ? nTSUICAS::CustomContentGroup() : packageGroup, id, 0};
    outfit->SetKey(key);
    const bool saved =
        clothing::PersistSystem()->SaveResource(outfit.Get(), request.mAsReward ? package->GetPersistDBSegment() : nullptr);
    if (savedKey) *savedKey = key;
    if (!saved) return false;
    if (isBreed && (request.mName || request.mAsReward) &&
        !SaveBreedName(outfit.Get(), cRZString(request.mName ? request.mName : ""), packageGroup)) {
        return false;
    }

    cRZAutoRefCount<cITSSimFragment> fragment;
    GZCOM()->GetClassObject(kFragmentType, kFragmentIid, fragment.AsPPVoid());
    fragment->SetKey({kFragmentType, packageGroup, id, 0});
    fragment->SetObjectKey(key);
    fragment->SetBinKey(request.mAsReward ? GetRewardBinKey(request.mBinKey) : request.mBinKey);
    CachedService<cITSBinCatalog, ts2_rva_10faf78, cTSBinCatalog::kServiceId, cTSBinCatalog::kIid>()->AddFragment(
        fragment.Get(), package->GetPersistDBSegment(), true);
    SegmentOf(package)->Flush();
    return true;
}

bool __cdecl SavePetBreed(cITSSimOutfitData *pet, bool asEdited, const Key *binKey, cRZAutoRefCount<cITSBinInfo> *bin,
                          const char *name, uint32_t, bool asReward, Key *savedKey)
{
    SaveRequest request;
    request.mPet = pet;
    request.mBinKey = *binKey;
    request.mAsReward = asReward;
    request.mAsEdited = asEdited;
    request.mName = name;
    return SavePetOutfit(request, *bin, savedKey);
}

} // namespace pet_bin
