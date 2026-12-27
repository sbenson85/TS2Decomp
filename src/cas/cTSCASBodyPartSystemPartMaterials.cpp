// nTSCASCore::cTSCASBodyPartSystem: the composite materials of a part's subsets, from the skin or fur and the overlays that are on
// (lane 261224s).
//   0xcfb1d0  cTSCASBodyPartSystem::BuildPartMaterial
//   0xcef2e0  cTSCASBodyPartSystem::CollectMaterialLayers
//   0xce9360  cSkinWithMaterialFilter::Accept
//   0xce9390  cTextureOverlayFilter::Accept
#include "cas/AgeBits.h"
#include "cas/SkinTextureLayers.h"
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemFilters.h"
#include "cas/cTSCASBodyPartSystemResources.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinMaterialOverride.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "sg/CompositedTextureFactories.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "ts/cTSSimDNA.h" // SkinKeyToText, SkinKeyToGZString

#include <algorithm>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace nTSCASCore {

using namespace parts;

namespace {

constexpr uint32_t kHumanSpecies = 1; // AgeIndexBit's species
constexpr uint32_t kElders = 0x10;    // PartKindBit's ages
constexpr int32_t kFirstFurLayer = 4; // of PartMaterial::mLayer: the fur's cards and the tail, blended over the shape's own material

// cITSSkinEntryBase::GetParts' categories.
constexpr uint32_t kFacePart = 0x2;
constexpr uint32_t kFaceParts = 0x282;         // with a pet's
constexpr uint32_t kBodyAndTailParts = 0x3d48;

// The hair colours whose overlays every hair tone goes back to: black, and grey for elders.
constexpr cGZPersistResourceKey kBlackHairTone{1, 0, 0, 0};
constexpr cGZPersistResourceKey kGreyHairTone{5, 0, 0, 0};
constexpr const char *kDefaultSkinToneText = "00000002-0000-0000-0000-000000000000";
constexpr const char *kFaceSubset = "face";

const cGZPersistResourceKey &AsKey(const uint8_t (&block)[16])
{
    return *reinterpret_cast<const cGZPersistResourceKey *>(block);
}

std::string TextOf(const cGZPersistResourceKey &guid)
{
    GZServiceString text;
    SkinKeyToText(&guid, &text);
    return text.c_str();
}

// The skins (or overlays) that a filter accepts, one at most.
SkinPtrVector FindSkin(cSkinWithMaterialFilter &filter)
{
    SkinPtrVector found;
    SkinCatalog()->FindType1Matching(&found, static_cast<cITSSkinFilter *>(&filter), true, 1);
    return found;
}
cITSTextureOverlayEntry *FindOverlay(cTextureOverlayFilter &filter)
{
    SkinPtrVector found;
    SkinCatalog()->FindType4Matching(&found, static_cast<cITSSkinBaseFilter *>(&filter), true, 1);
    return found.empty() ? nullptr : static_cast<cITSTextureOverlayEntry *>(found.front());
}

// The material a Sim's skin has for the face: of a face with these tones, or else of any with the default skin tone. Without a name
// when there is none.
TextureLayer FaceLayer(uint32_t ages, uint32_t genders, uint32_t species, const cGZPersistResourceKey &skinTone,
                       const cGZPersistResourceKey &hairTone)
{
    constexpr uint32_t kSkinCategory = 0x80;
    constexpr uint32_t kHidden = 8; // of cITSSkinEntryBase::GetFlags
    using Filter = cTSCommonSkinFilterBase;
    const cRZAutoRefCount<cSkinWithMaterialFilter> filter(new cSkinWithMaterialFilter(0));
    filter->SetAges(ages);
    filter->SetGenders(genders);
    filter->SetSkinTone(skinTone);
    filter->SetHairTone(hairTone);
    filter->SetSpecies(species);
    filter->SetParts(kFacePart);
    filter->SetCategory(kSkinCategory);
    filter->SetExcludedFlags(kHidden);
    SkinPtrVector found = FindSkin(*filter.Get());
    if (found.empty()) {
        filter->SetSkinTone(GuidOf(kDefaultSkinToneText));
        filter->SetCriteria(Filter::kHairTone, false);
        filter->SetCriteria(Filter::kExcludedFlags, false);
        found = FindSkin(*filter.Get());
    }

    TextureLayer face;
    if (found.empty()) return face;
    MaterialOverrideList materials;
    static_cast<cITSSkinEntry *>(found.front())->GetMaterialOverrides(materials);
    for (cITSSkinMaterialOverride *const material : materials) {
        if (_stricmp(material->GetSubset(), kFaceSubset) != 0) continue;
        if (FindMaterialName(material->GetResourceKey(), face.mMaterial)) break;
    }
    return face;
}

// Where a Sim's own hair tone has no overlay: the one for the tone's proxy, else for the hair colour every tone goes back to.
cITSTextureOverlayEntry *FindOverlayForLikeTone(cTextureOverlayFilter &filter, cITSHairToneEntry *hairTone, uint32_t ages)
{
    const cGZPersistResourceKey own = filter.mHairTone;
    const auto findFor = [&](const cGZPersistResourceKey &tone) -> cITSTextureOverlayEntry * {
        if (IsSameKey(tone, own)) return nullptr;
        filter.mHairTone = tone;
        cITSTextureOverlayEntry *const overlay = FindOverlay(filter);
        filter.mHairTone = own;
        return overlay;
    };
    if (hairTone != nullptr) {
        if (cITSTextureOverlayEntry *const overlay = findFor(*hairTone->GetProxy())) return overlay;
    }
    return findFor(ages == kElders ? kGreyHairTone : kBlackHairTone);
}

// The overlays to put on, one of each bin: the last that came, in the place of the first.
class OverlaysByBin {
public:
    void Add(cITSTextureOverlayEntry *overlay)
    {
        const uint32_t bin = overlay->GetBin();
        const auto same = std::find_if(mBins.begin(), mBins.end(), [bin](const Bin &each) { return each.mBin == bin; });
        if (same != mBins.end()) same->mOverlay = overlay;
        else mBins.push_back({bin, overlay});
    }
    // From the lowest layer up; those of one layer in the order they came.
    std::vector<cITSTextureOverlayEntry *> ByLayer() const
    {
        std::vector<cITSTextureOverlayEntry *> overlays;
        for (const Bin &bin : mBins) overlays.push_back(bin.mOverlay);
        std::stable_sort(overlays.begin(), overlays.end(), [](cITSTextureOverlayEntry *a, cITSTextureOverlayEntry *b) {
            return a->GetLayer() < b->GetLayer();
        });
        return overlays;
    }

private:
    struct Bin {
        uint32_t mBin;
        cITSTextureOverlayEntry *mOverlay;
    };
    std::vector<Bin> mBins;
};

void SetNumber(nGZSceneGraph::cIMaterialDefinition &material, const char *property, uint32_t number)
{
    material.SetProperty(property, std::to_string(static_cast<int32_t>(number)).c_str());
}

} // namespace

bool cSkinWithMaterialFilter::Accept(cISkinPartFull *skin)
{
    return cTSSkinFilter::Accept(skin) && reinterpret_cast<cITSSkinEntry *>(skin)->HasMaterialOverrides();
}

bool cTextureOverlayFilter::Accept(cITSSkinEntryBase *entry)
{
    // The subtypes (cITSTextureOverlayEntry::GetSubtype) that go on the body whatever their parts: eye colours, and 0xd.
    constexpr uint32_t kBodySubtypes[] = {3, 0xd};

    if (!cTSSkinBaseFilter::Accept(entry)) return false;
    const auto forOtherCoats = [this](cITSSkinEntryBase *of) {
        const uint32_t coats = of->GetPetCoats();
        return coats != 0 && mCoats != 0 && (coats & mCoats) == 0;
    };
    if (mSpecies != kHumanSpecies && forOtherCoats(entry)) return false;
    cRZAutoRefCount<cITSTextureOverlayEntry> overlay;
    entry->QueryInterface(cITSTextureOverlayEntry::kInterfaceId, overlay.AsPPVoid());
    if (!overlay) return false;
    if (!KeysMatch(mSkinTone, *overlay->GetSkinTone()) || !KeysMatch(mHairTone, *overlay->GetHairTone())) return false;
    if (mSpecies == kHumanSpecies) return true;

    const uint32_t coats = overlay->GetSkinEntryBase()->GetPetCoats();
    if (coats != 0 && (coats & mCoats) == 0) return false;
    if (std::ranges::count(kBodySubtypes, overlay->GetSubtype()) != 0) return mGroup == kBodyGroup;
    const uint32_t parts = entry->GetParts();
    if (mGroup == kFaceGroup) return (parts & kFaceParts) != 0;
    return mGroup == kBodyGroup && (parts & kBodyAndTailParts) != 0;
}

void cTSCASBodyPartSystem::CollectMaterialLayers(uint32_t kind, uint32_t key, const PartMaterial *material, TextureLayers *layers,
                                                 std::vector<std::string> *overlays)
{
    layers->clear();
    overlays->clear();
    uint32_t group = material->mRebuildable;
    int32_t layer = material->mLayer;
    const uint32_t ages = PartKindBit(kind == 7 ? 3 : kind);
    const uint32_t genders = PartSubKindCode(mAge == 0 ? key : 0); // pets' parts are the same for both
    const uint32_t species = AgeIndexBit(mAge);
    const cGZPersistResourceKey &skinTone = AsKey(mGuids[0]);
    const cGZPersistResourceKey &hairTone = AsKey(mGuids[1]);
    const TextureWearer wearer = {ages, genders, species, mCoatFlags};
    if (group == kLeftEyeGroup) {
        if (AppendEyeLayer(AsKey(mGuids[2]), wearer, *layers)) return;
        group = kBodyGroup;
        layer = 2;
    }

    if (mAge == 0) {
        layers->push_back(FaceLayer(ages, genders, species, skinTone, hairTone));
    } else if (const BodyPartEntry *const fur = FindNewestKind5()) {
        BodyPartItemVector genes;
        if (mUsesPlainCoat != 0 && layer >= kFirstFurLayer) {
            BodyPartItem &gene = genes.emplace_back();
            const SkinKey guid = DefaultGeneGuid(species, 2);
            SkinKeyToGZString(&guid.type, gene.mFirst.AsInterface());
            gene.mValue = 0xff;
        } else {
            genes = fur->mItems;
            if (ages == kElders) genes.push_back(ElderGene(species));
        }
        AppendGeneLayers(genes, wearer, mCategoryMask, group, *layers);
    }

    // The newest record of an overlay says whether it is on.
    std::map<std::string, bool, RegionNameNoCaseLess> isOn;
    for (const BodyPartEntry &record : *mStack) {
        if (record.mKind == 3) isOn[record.Name()] = record.mWeight > 0.5f;
    }

    const cRZAutoRefCount<cTextureOverlayFilter> filter(new cTextureOverlayFilter);
    filter->SetAges(ages);
    filter->SetGenders(genders);
    filter->SetSpecies(species);
    filter->mSkinTone = skinTone;
    filter->mHairTone = hairTone;
    filter->mCoats = mCoatFlags;
    filter->mGroup = group;
    OverlaysByBin found;
    for (const BodyPartEntry &record : *mStack) {
        if (record.mKind != 3 || !isOn[record.Name()]) continue;
        overlays->push_back(std::string(record.Name()) + ","); // as cafOverlay%d lists them
        filter->SetFamily(GuidOf(record.Name())); // an overlay's name is the text of its family
        filter->SetParts(mAge == 0 ? kFacePart : mCategoryMask);
        cITSTextureOverlayEntry *overlay = FindOverlay(*filter.Get());
        if (overlay == nullptr && mAge == 0) overlay = FindOverlayForLikeTone(*filter.Get(), FindHairTone(), ages);
        if (overlay != nullptr) found.Add(overlay);
    }
    for (cITSTextureOverlayEntry *const overlay : found.ByLayer()) AppendOverlayLayer(overlay, *layers, true);
}

const char *cTSCASBodyPartSystem::BuildPartMaterial(const PartMaterial *material, uint32_t kind, uint32_t key, uint32_t age,
                                                    uint8_t reloadExisting)
{
    nGZSceneGraph::cIMaterialManager *const manager = GetCachedQueriedObject();
    TextureLayers layers;
    std::vector<std::string> overlays;
    CollectMaterialLayers(kind, key, material, &layers, &overlays);
    if (layers.empty()) return nullptr;

    const bool isFur = material->mLayer >= kFirstFurLayer;
    if (isFur && !material->mShapeMaterial.IsEmpty()) layers.front().mMask.emplace(material->mShapeMaterial);
    std::vector<cIGZString *> names, masks;
    std::vector<uint32_t> amounts;
    for (TextureLayer &layer : layers) {
        names.push_back(layer.mMaterial.AsInterface());
        masks.push_back(layer.mMask ? layer.mMask->AsInterface() : nullptr);
        amounts.push_back(layer.mAmount);
    }
    cRZString name;
    const uint32_t id = nTSSG::BuildCompositeMaterialTextures(&names, &masks, &amounts, name.AsInterface(), reloadExisting, true,
                                                              isFur, isFur, isFur ? material->mShapeMaterial.ToChar() : nullptr);
    auto *const built = static_cast<nGZSceneGraph::cIMaterialDefinition *>(manager->GetInfo(static_cast<int32_t>(id)).material);
    if (built == nullptr) return nullptr;

    SetNumber(*built, "paramAge", kind);
    SetNumber(*built, "paramGender", key);
    SetNumber(*built, "paramSpecies", age);
    SetNumber(*built, "cafNumOverlays", static_cast<uint32_t>(overlays.size()));
    for (size_t i = 0; i < overlays.size(); ++i) {
        built->SetProperty(("cafOverlay" + std::to_string(i)).c_str(), overlays[i].c_str());
    }
    built->SetProperty("cafHairTone", TextOf(AsKey(mGuids[1])).c_str());
    built->SetProperty("cafSkinTone", TextOf(AsKey(mGuids[0])).c_str());
    return built->GetMaterialName();
}

} // namespace nTSCASCore
