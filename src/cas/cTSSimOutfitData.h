#pragma once
#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector
#include "cas/cTSSkinCatalog.h"      // SkinKeyLess
#include "cas/cTSSkinBase.h"         // cITSBinableResource
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZSelfDescribing.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "cas/NameVector.h"
#include "sg/cSkinExtension.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

class cIGZPersistDBSegment;
class cIGZPersistResourceKeyFilter;
class cIGZPersistResourceManager;
namespace ifaces {
class cITSPersistSystem;
}
namespace nGZSceneGraph {
class cICompositionTreeNode;
class cIObjectGraphNode;
class cIResourceNode;
class cIShape;
}

// nTSCASCore::cTSSimOutfitData: what a Sim wears and looks like, as Create-a-Sim edits it and a package stores it. RVAs
// are 1.18.0.187.
//
// An outfit names a Sim's ages, genders and species, its skin tone, hair tone and eye colours, and lists for each category
// of clothes (everyday, formal, ...) and each part of the body (hair, top, ...) the resource keys of the skins worn there.
// A second set of lists holds overrides (gameplay outfits put over the chosen ones). Pets have two body options, a second
// eye colour and coat layers besides.
//
// Faces: +0 cITSSimOutfitData (vtable 0xe8b25c, 116 slots), +4 cITSBinableResource (0xe8b430), +8 cIGZSelfDescribing
// (0xe8b444). Made by Create (the class object) and by cTSBinInfoFactory for a stored one.
namespace nTSCASCore {

// The categories and parts of an outfit are bit masks; one list of keys belongs to one bit of each. The names are the
// community's for the values the skin resources' "category" and "parts" properties hold.
enum OutfitCategory : uint32_t {
    kCategoryCasual1 = 0x1, // what a list of another category is filled from
    kCategorySwimwear = 0x8,
    kCategorySleepwear = 0x10,
    kCategoryFormal = 0x20,
    kCategoryUnderwear = 0x40,
    kCategorySkinTone = 0x80,
    kCategoryMaternity = 0x100,
    kCategoryAthletic = 0x200,
    kCategoryTryOn = 0x400,
    kCategoryNakedOverlay = 0x800,
    kCategoryOuterwear = 0x1000,
    kAllCategories = 0x1fff,

    kBareCategories = kCategorySkinTone | kCategoryNakedOverlay, // the Sim itself
    kClothedCategories = kCategoryCasual1 | kCategorySwimwear | kCategorySleepwear | kCategoryFormal | kCategoryUnderwear |
                         kCategoryMaternity | kCategoryAthletic | kCategoryTryOn | kCategoryOuterwear,
};
enum OutfitPart : uint32_t {
    kPartHair = 0x1,
    kPartFace = 0x2,
    kPartTop = 0x4,
    kPartBody = 0x8,
    kPartBottom = 0x10,
    kPartAccessory = 0x20,
    kPartTailLong = 0x40,
    kPartEarsUp = 0x80,
    kPartTailShort = 0x100,
    kPartEarsDown = 0x200,
    kPartBrushTailLong = 0x400,
    kPartBrushTailShort = 0x800,
    kPartSpitzTail = 0x1000,
    kPartBrushSpitzTail = 0x2000,
    kAllParts = 0x3fff,

    kHumanParts = 0x3f, // the first six
    kEarParts = kPartEarsUp | kPartEarsDown,
    kTailParts = kPartTailLong | kPartTailShort | kPartBrushTailLong | kPartBrushTailShort | kPartSpitzTail |
                 kPartBrushSpitzTail,
    kPetParts = kPartFace | kPartBody | kPartAccessory | kEarParts | kTailParts,
    kSeparates = kPartTop | kPartBottom,
    kClothes = kSeparates | kPartBody,
};
constexpr uint32_t kOutfitCategoryCount = 13;
constexpr uint32_t kOutfitPartCount = 14;
enum PetBodyOption : uint32_t { kPetEars, kPetTail, kPetBodyOptionCount };

enum OutfitAge : uint32_t {
    kAgeToddler = 0x1,
    kAgeChild = 0x2,
    kAgeTeen = 0x4,
    kAgeAdult = 0x8,
    kAgeElder = 0x10,
    kAgeBaby = 0x20,
    kAgeYoungAdult = 0x40,
};
enum OutfitSpecies : uint32_t {
    kSpeciesHuman = 0x1,
    kSpeciesLargeDog = 0x2,
    kSpeciesSmallDog = 0x4,
    kSpeciesCat = 0x8,
};
constexpr uint32_t kPetSpecies = kSpeciesLargeDog | kSpeciesSmallDog | kSpeciesCat;
constexpr uint32_t kFitnessFat = 2; // GetFitness
constexpr uint32_t kAnySkinFlags = 0xffffffff; // RandomizeMissing

// What CopyFrom copies, and what an outfit says of itself in GetValidParts.
enum OutfitAspect : uint32_t {
    kAspectSkinTone = 0x1, // with the skin under the clothes
    kAspectHairTone = 0x2,
    kAspectHair = 0x4,
    kAspectFace = 0x8, // a pet's: all of its body
    kAspectAccessories = 0x10,
    kAspectClothes = 0x20,
    kAspectFitness = 0x40,
    kAspectAges = 0x80,
    kAspectGenders = 0x100,
    kAspectSpecies = 0x200,
    kAspectNakedOverlays = 0x400,
    kAspectCoatShape = 0x800,
    kAspectCoatLayers = 0x1000,
    kAspectCoatFlags = 0x2000,
    kAspectIdentity = 0x4000, // the creator, the product, the active category and what the parts' values and flags are
    kAspectEyeColor = 0x8000,
    kAllAspects = 0xffff,
};

// The questions GetPartVariant answers. A tone's or an eye colour's answer is its place in the game's own list (from 2;
// 1: a custom one); the others are 0 or 1. The ones from kVariantFacialHair on ask whether the Sim's face wears an overlay of a subtype
// (cTSSimOutfitDataVariants.cpp has the subtypes) and, for some, of a bin (its layer).
enum OutfitVariant : uint32_t {
    kVariantHairTone = 0,
    kVariantSkinTone = 1,
    kVariantEyeColor = 2,
    kVariantFacialHair = 3,
    kVariantGlasses = 4,     // tentative: the face accessories of bin 15
    kVariantMakeup = 5,
    kVariantFullFaceMakeup = 6,
    kVariantFlaggedHair = 7, // the hair worn has the flag 2
    kVariantHat = 9,           // tentative; only answered once another overlay question was: 0 when asked first
    kVariantPetPaccs = 10,     // the pet has names in its "pacc" list
    kVariantAccessory = 11,    // any face accessory or jewelry
};

// One layer of a pet's coat: a texture seen through a mask.
struct CoatLayer {
    cRZString mTexture;       // +0x00
    cRZString mMask;          // +0x20
    uint32_t mMaskAmount = 0; // +0x40
};
static_assert(sizeof(CoatLayer) == 0x44, "CoatLayer size");
using CoatLayerVector = std::vector<CoatLayer, GZServiceAllocator<CoatLayer>>;

// Names of the modifiers a pet's look is made of (the body part system fills the lists too).
using OutfitNameVector = NameVector;

// The named change of shape a pet's coat makes, and how much of it.
struct CoatShapeMod {
    cRZString mName;      // +0x00
    float mAmount = 0.0f; // +0x20
};
static_assert(sizeof(CoatShapeMod) == 0x24, "CoatShapeMod size");

// The lists of keys, by (category << 16) | part.
using OutfitPartKeyMap = std::map<uint32_t, ResourceKeyVector>;
static_assert(sizeof(OutfitPartKeyMap) == 8, "MSVC 14.40 map");
constexpr uint32_t OutfitPartMapKey(uint32_t parts, uint32_t category) { return category << 16 | (parts & 0xffff); }

// The models BuildPartModels makes for one age, each counted, and the category each is worn in.
using OutfitModelVector = std::vector<cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode>>;

// A skin taken off a model but kept, with the extensions it took along, to be put on again.
struct KeptSkin {
    struct Extension {
        nGZSceneGraph::cIObjectGraphNode *mOwner; // not counted
        cRZAutoRefCount<nGZSceneGraph::cIExtension> mExtension;
    };
    void *mModel = nullptr;                               // +0x00  the model it was on (mKeptSkinsModel then), not counted
    cRZAutoRefCount<nGZSceneGraph::cISkinExtension> mSkin; // +0x04
    std::vector<Extension> mExtensions;                   // +0x08  the last first
    uint32_t mTakenOffAt = 0;                             // +0x14  clock()
};
static_assert(sizeof(KeptSkin) == 0x18, "KeptSkin size");
using KeptSkinMap = std::map<SkinKey, KeptSkin, SkinKeyLess>;
static_assert(sizeof(KeptSkinMap) == 8, "MSVC 14.40 map");

// The skins found for each part, by its bit (its nodes come from the allocator service).
using KeysByPart = std::map<int32_t, ResourceKeyVector, std::less<int32_t>, GZServiceAllocator<std::pair<const int32_t, ResourceKeyVector>>>;
static_assert(sizeof(KeysByPart) == 8, "MSVC 14.40 map");

// 0xb931c0 (__cdecl): adds `key` to the list of each part.
void __cdecl AddKeyToParts(KeysByPart &byPart, uint32_t parts, const cGZPersistResourceKey &key);

// Whether a Sim of `species` can wear something on that part (inline in the game).
bool SpeciesHasPart(uint32_t species, uint32_t part);

// 0xb605c0 (__cdecl): the parts a Sim of that species has. A pet's ears and tail are its body options'; without one
// (or when it is not installed) the ears stand up, a cat's aside, and the tail is long.
uint32_t __cdecl PartsOfSpecies(uint32_t species, const cGZPersistResourceKey *petBodyOptions);

// 0xb92f70 (__cdecl): adds `key` to the list, after the skins of its own priority or a lower one (GetPriority). Nothing when
// it is there already, or when the list has keys and no skin goes by this one.
void __cdecl InsertByPriority(ResourceKeyVector &keys, const cGZPersistResourceKey &key);

// The slots every method below is declared at follow cIGZPersistResource's 3-11.
class cITSSimOutfitData : public cIGZPersistResource {
public:
    static constexpr uint32_t kInterfaceId = 0xac598ea8;

    // slot 12, 0xb93940: `what`: OutfitAspect bits
    virtual void CopyFrom(cITSSimOutfitData *source, uint32_t what) = 0;
    // slot 13, 0xb93910
    virtual void CopyAllFrom(cITSSimOutfitData *source) = 0;
    // slot 14, 0xb98a50
    virtual bool FillMissingHair() = 0;
    // slot 15, 0xba6f60: whether the override part keys are worn. The dialogs that try clothes on turn them off meanwhile
    virtual void SetWearOverrides(bool value) = 0;
    // slot 16, 0xb9d6c0 (ax)
    virtual uint16_t GetProduct() = 0;
    // slot 17, 0xb94ce0
    virtual const cGZPersistResourceKey *GetCreator() = 0;
    // slot 18, 0xb9aa80
    virtual bool IsBaseGameProduct() = 0;
    // slot 19, 0xbaa270
    virtual bool WearsOverrides() = 0;
    // slot 20, 0xb93780: every part the species needs is a valid one
    virtual bool HasAllValidParts() = 0;
    // slot 21, 0x1674d0 (folded): OutfitAspect bits
    virtual uint32_t GetValidParts() = 0;
    // slot 22, 0x145520 (folded)
    virtual uint32_t GetAges() = 0;
    // slot 23, 0x169f60 (folded)
    virtual uint32_t GetGenders() = 0;
    // slot 24, 0xba9f80
    virtual uint32_t GetSpecies() = 0;
    // slot 25, 0x16e970 (folded)
    virtual uint32_t GetAllowedParts() = 0;
    // slot 26, 0xb9aa50
    virtual uint32_t GetHeadParts() = 0;
    // slot 27, 0xba9f90 (4 bytes, never hooked)
    virtual float GetStretch() = 0;
    // slot 28, 0xba7d40 (4 bytes, never hooked)
    virtual const cGZPersistResourceKey *GetSkinTone() = 0;
    // slot 29, 0x237d60 (folded)
    virtual const cGZPersistResourceKey *GetHairTone() = 0;
    // slot 30, 0x1d3ae0 (folded)
    virtual const cGZPersistResourceKey *GetEyeColor() = 0;
    // slot 31, 0x4e4420 (folded)
    virtual const cGZPersistResourceKey *GetAltEyeColor() = 0;
    // slot 32, 0xb9bea0
    virtual const cGZPersistResourceKey *GetPetBodyOption(uint32_t index) = 0;
    // slot 33, 0x24bdb0 (folded)
    virtual uint32_t GetCoatFlags() = 0;
    // slot 34, 0xa6cc50 (folded)
    virtual const CoatLayerVector *GetCoatLayers() = 0;
    // slot 35, 0x558330 (folded)
    virtual const OutfitNameVector *GetPsdNames() = 0;
    // slot 36, 0x60d700 (folded)
    virtual const OutfitNameVector *GetPbdNames() = 0;
    // slot 37, 0xb9be90
    virtual const OutfitNameVector *GetPaccNames() = 0;
    // slot 38, 0x5b17f0 (folded)
    virtual const CoatShapeMod *GetCoatShapeMod() = 0;
    // slot 39, 0x1c6e40 (folded)
    virtual const cGZPersistResourceKey *GetSkeletonKey() = 0;
    // slot 40, 0x1674c0 (folded)
    virtual uint32_t GetFitness() = 0;
    // slot 41, 0x6f6de0 (folded)
    virtual uint32_t GetActiveCategory() = 0;
    // slot 42, 0xb993b0: null when never set
    virtual ResourceKeyVector *FindPartKeys(uint32_t parts, uint32_t category) = 0;
    // slot 43, 0xb9a8e0
    virtual ResourceKeyVector *FindOverridePartKeys(uint32_t parts, uint32_t category) = 0;
    // slot 44, 0xb9a9e0
    virtual bool HasPartKeys(uint32_t parts, uint32_t category, bool overrides) = 0;
    // slot 45, 0x1cc670 (folded)
    virtual cIGZUnknown *GetKeptSkinsModel() = 0;
    // slot 46, 0xb99410
    virtual uint32_t GetPartValue(uint32_t part) = 0;
    // slot 47, 0xbaa250
    virtual bool HasPartFlags(uint32_t parts) = 0;
    // slot 48, 0xba69d0
    virtual void SetCreator(const cGZPersistResourceKey &creator) = 0;
    // slot 49, 0xba6e10
    virtual void SetProduct(uint16_t product) = 0;
    // slot 50, 0x1e4d40 (folded)
    virtual void SetAges(uint32_t ages) = 0;
    // slot 51, 0x3a6450 (folded)
    virtual void SetGenders(uint32_t genders) = 0;
    // slot 52, 0xba6f10
    virtual void SetSpecies(uint32_t species) = 0;
    // slot 53, 0xba6f70: after the species or a pet body option changed
    virtual void UpdateAllowedParts() = 0;
    // slot 54, 0xba6f30
    virtual void SetStretch(float stretch) = 0;
    // slot 55, 0xba6ea0
    virtual void SetSkinTone(const cGZPersistResourceKey &tone) = 0;
    // slot 56, 0xba6be0
    virtual void SetHairTone(const cGZPersistResourceKey &tone) = 0;
    // slot 57, 0xb81c80
    virtual void SetEyeColor(const cGZPersistResourceKey &color) = 0;
    // slot 58, 0xb81970
    virtual void SetAltEyeColor(const cGZPersistResourceKey &color) = 0;
    // slot 59, 0xba6d00
    virtual void SetPetBodyOption(uint32_t index, const cGZPersistResourceKey &option) = 0;
    // slot 60, 0x3af6b0
    virtual void SetCoatFlags(uint32_t flags) = 0;
    // slot 61, 0xba6d60
    virtual void SetCoatLayers(const CoatLayerVector &layers) = 0;
    // slot 62, 0xba6de0
    virtual void SetPsdNames(const OutfitNameVector &names) = 0;
    // slot 63, 0xba6cd0
    virtual void SetPbdNames(const OutfitNameVector &names) = 0;
    // slot 64, 0xba6ca0
    virtual void SetPaccNames(const OutfitNameVector &names) = 0;
    // slot 65, 0xba6da0
    virtual void SetCoatShapeMod(const CoatShapeMod &mod) = 0;
    // slot 66, 0xb90930 (folded)
    virtual void SetSkeletonKey(const cGZPersistResourceKey &key) = 0;
    // slot 67, 0x3bdbd0
    virtual void SetFitness(uint32_t fitness) = 0;
    // slot 68, 0x3326e0 (folded)
    virtual void SetValidParts(uint32_t parts) = 0;
    // slot 69, 0xba6920
    virtual void SetActiveCategory(uint32_t category) = 0;
    // slot 70, 0xb92df0
    virtual void AddPartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key) = 0;
    // slot 71, 0xb92e90
    virtual void AddOverridePartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key) = 0;
    // slot 72, 0xb92d60: nothing for null or no keys
    virtual void AddPartKeys(uint32_t parts, uint32_t category, const ResourceKeyVector *keys) = 0;
    // slot 73, 0xba6b10: the only key
    virtual void SetPartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key) = 0;
    // slot 74, 0xba6c60
    virtual void SetOverridePartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key) = 0;
    // slot 75, 0xba6ab0: the only keys; none for null
    virtual void SetPartKeys(uint32_t parts, uint32_t category, const ResourceKeyVector *keys) = 0;
    // slot 76, 0xb94920
    virtual void CopyCategory(uint32_t from, uint32_t to, bool onlyAvailable, uint32_t parts) = 0;
    // slot 77, 0xb94a20
    virtual void CopyPartsFrom(cITSSimOutfitData *source, uint32_t sourceCategory, uint32_t category, uint32_t parts,
                               bool keepExisting) = 0;
    // slot 78, 0xb949e0
    virtual void CopyCategoriesFrom(cITSSimOutfitData *source, uint32_t categories, uint32_t parts, bool keepExisting) = 0;
    // slot 79, 0xba2fc0
    virtual bool RemovePartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key) = 0;
    // slot 80, 0xba2e90
    virtual uint32_t RemoveMatchingPartKeys(uint32_t parts, uint32_t category, cIGZPersistResourceKeyFilter *filter) = 0;
    // slot 81, 0xb93650
    virtual void ClearCategory(uint32_t category) = 0;
    // slot 82, 0xb93670
    virtual void ClearPartKeys(uint32_t parts, uint32_t category) = 0;
    // slot 83, 0xb936e0
    virtual void ClearOverridePartKeys(uint32_t parts, uint32_t category) = 0;
    // slot 84, 0xb934c0: the overrides too
    virtual void ClearAllPartKeys() = 0;
    // slot 85, 0xb93700
    virtual void ResetPetBodyOptions() = 0;
    // slot 86, 0xb95470
    virtual void WriteToPropertySet(cIGZPropertySetString *props, ResourceKeyVector *keys) = 0;
    // slot 87, 0xba0580
    virtual void ReadFromPropertySet(cIGZPropertySetString *props, const ResourceKeyVector *keys,
                                     cIGZPersistDBSegment *segment) = 0;
    // slot 88, 0xb94aa0
    virtual void LoadSkeletonModel(nGZSceneGraph::cICompositionTreeNode **out) = 0;
    // slot 89, 0xb94cf0
    virtual void SelectDefaultSkeleton() = 0;
    // slot 90, 0xba76e0
    virtual void ApplyParts(nGZSceneGraph::cICompositionTreeNode *model, uint32_t category, uint32_t parts, bool undoFirst,
                            bool neverReuse) = 0;
    // slot 91, 0xba6f90
    virtual void ApplyFitnessMorphs(nGZSceneGraph::cICompositionTreeNode *model) = 0;
    // slot 92, 0xba73e0
    virtual void ApplyDefaultParts(nGZSceneGraph::cICompositionTreeNode *model,
                                   nGZSceneGraph::cICompositionTreeNode *mesh) = 0;
    // slot 93, 0xb9c8c0
    virtual void BuildPartModels(uint32_t age, uint32_t gender, OutfitModelVector *models,
                                 std::vector<uint32_t> *categories) = 0;
    // slot 94, 0xba6520: gives the models their names and keys and stores their resources
    virtual void SavePartModels(OutfitModelVector *models, cIGZPersistDBSegment *segment, const char *name,
                                uint32_t group) = 0;
    // slot 95, 0xb9be40
    virtual bool MergeFrom(cITSSimOutfitData *source) = 0;
    // slot 96, 0xba70d0
    virtual void SelectSkinToneParts() = 0;
    // slot 97, 0xba9da0
    virtual void AttachSkin(nGZSceneGraph::cICompositionTreeNode *model, nGZSceneGraph::cICompositionTreeNode *mesh,
                            nGZSceneGraph::cIShape *shape, uint32_t word, const char *name, bool replace) = 0;
    // slot 98, 0xb9d780: picks at random what the outfit does not have yet (GetValidParts), among what is installed for the
    // Sim. `requiredFlags`: a skin, tone or overlay needs one of these flags (cITSSkinEntryBase::GetFlags), kAnySkinFlags:
    // none; `excludedFlags`: it may have none of these.
    virtual void RandomizeMissing(uint32_t requiredFlags, uint32_t excludedFlags) = 0;
    // slot 99, 0xba3e40
    virtual bool SaveFaceSkins(cIGZPersistDBSegment *segment, uint32_t group, bool applyLook, bool onlyOwnAge,
                               const cGZPersistResourceKey *hairTone, const cGZPersistResourceKey *skinTone,
                               uint32_t archetypeInstance) = 0;
    // slot 100, 0xb9ac90: makes `target` the same Sim at another age
    virtual bool MakeForAge(uint32_t age, cITSSimOutfitData *target, bool newClothes) = 0;
    // slot 101, 0xb9aaa0
    virtual bool ArePartsAvailable(const ResourceKeyVector *keys) = 0;
    // slot 102, 0xba6930: whether skins are kept when taken off (KeepSkin); those there are go when not
    virtual void SetKeepSkins(bool keep) = 0;
    // slot 103, 0xba6970: the model whose skins are kept; the ones of the model before go
    virtual void SetKeptSkinsModel(cIGZUnknown *model) = 0;
    // slot 104, 0xb9c110
    virtual void PreloadParts(uint32_t category, uint32_t parts) = 0;
    // slot 105, 0xb93810
    virtual void CopyKeptSkinsFrom(cIGZUnknown *source) = 0;
    // slot 106, 0xba3490
    virtual bool PreloadPartTextures(uint32_t category, uint32_t part) = 0;
    // slot 107, 0xb93300
    virtual void UndoSkins(nGZSceneGraph::cICompositionTreeNode *node, uint32_t word) = 0;
    // slot 108, 0xba3280
    virtual void VisitSkeletonNodes(nGZSceneGraph::cICompositionTreeNode *model) = 0;
    // slot 109, 0xba6f00
    virtual void SetContentGroup(uint32_t group) = 0;
    // slot 110, 0xba6b50
    virtual void SetPartValues(uint32_t parts, uint32_t value) = 0;
    // slot 111, 0xba6a20
    virtual void SetPartFlags(uint32_t parts, bool on) = 0;
    // slot 112, 0xb93690
    virtual void ClearVariantCache() = 0;
    // slot 113, 0xb99960: the answer for an OutfitVariant, remembered
    virtual uint16_t GetPartVariant(uint32_t category, uint32_t kind) = 0;
    // slot 114, 0xb950e0
    virtual bool ReplaceUnsuitableParts(uint32_t parts, uint32_t category, bool pickRandom) = 0;
    // slot 115, 0xb98af0
    virtual bool ApplyMeshOverlays(uint32_t categories) = 0;
};

class cTSSimOutfitData : public cITSSimOutfitData, public cITSBinableResource, public cIGZSelfDescribing {
public:
    static constexpr uint32_t kVTable = 0xe8b25c;               // +0, 116 slots
    static constexpr uint32_t kBinableVTable = 0xe8b430;        // +4, 4 slots
    static constexpr uint32_t kSelfDescribingVTable = 0xe8b444; // +8, 5 slots
    static constexpr uint32_t kClassId = 0xac598eac;

    cTSSimOutfitData();                // 0xb922d0
    ~cTSSimOutfitData() = default;     // 0xb928f0 (not virtual: Release's)
    static cTSSimOutfitData *Create(); // 0xb98ce0 (the class object kClassId)

    // cITSBinableResource (+4) shares GetProduct (its slot 3, a thunk).
    // cIGZSelfDescribing (+8): an outfit has nothing to say.
    bool Describe(void *target) override;     // 3, 0x18a7a0 (folded)
    bool DescribeMore(void *target) override; // 4, 0x18a7a0 (folded)

    bool QueryInterface(uint32_t iid, void **out) override; // 0, 0xb9d6f0 (+4 thunk 0xb9d76b, +8 thunk 0xb9d773)
    uint32_t AddRef() override;  // 1, 0x18e960 (folded)
    uint32_t Release() override; // 2, 0xba2e50

    cGZPersistResourceKey GetKey() override; // 3, 0xb81760 (folded)
    bool SetKey(const cGZPersistResourceKey &key) override; // 4, 0xba6c10
    uint32_t GetType() override;                            // 5, 0x15e550 (folded)
    uint32_t GetGroup() override;                           // 6, 0x15e970 (folded)
    uint32_t GetInstance() override;                        // 7, 0x15f390 (folded)
    bool SetType(uint32_t type) override;                   // 8, 0xba6f40
    bool SetGroup(uint32_t group) override;                 // 9, 0xba6ba0
    bool SetInstance(uint32_t instance) override;           // 10, 0xba6bf0
    uint32_t GetRefCount() override;                        // 11, 0x147d00 (folded)

    void CopyFrom(cITSSimOutfitData *source, uint32_t what) override; // 12, 0xb93940
    void CopyAllFrom(cITSSimOutfitData *source) override; // 13, 0xb93910
    bool FillMissingHair() override; // 14, 0xb98a50
    void SetWearOverrides(bool value) override; // 15, 0xba6f60
    uint16_t GetProduct() override; // 16, 0xb9d6c0
    const cGZPersistResourceKey *GetCreator() override; // 17, 0xb94ce0
    bool IsBaseGameProduct() override; // 18, 0xb9aa80
    bool WearsOverrides() override; // 19, 0xbaa270
    bool HasAllValidParts() override; // 20, 0xb93780
    uint32_t GetValidParts() override; // 21, 0x1674d0 (folded)
    uint32_t GetAges() override; // 22, 0x145520 (folded)
    uint32_t GetGenders() override; // 23, 0x169f60 (folded)
    uint32_t GetSpecies() override; // 24, 0xba9f80
    uint32_t GetAllowedParts() override; // 25, 0x16e970 (folded)
    uint32_t GetHeadParts() override; // 26, 0xb9aa50
    float GetStretch() override; // 27, 0xba9f90
    const cGZPersistResourceKey *GetSkinTone() override; // 28, 0xba7d40
    const cGZPersistResourceKey *GetHairTone() override; // 29, 0x237d60 (folded)
    const cGZPersistResourceKey *GetEyeColor() override; // 30, 0x1d3ae0 (folded)
    const cGZPersistResourceKey *GetAltEyeColor() override; // 31, 0x4e4420 (folded)
    const cGZPersistResourceKey *GetPetBodyOption(uint32_t index) override; // 32, 0xb9bea0
    uint32_t GetCoatFlags() override; // 33, 0x24bdb0 (folded)
    const CoatLayerVector *GetCoatLayers() override; // 34, 0xa6cc50 (folded)
    const OutfitNameVector *GetPsdNames() override; // 35, 0x558330 (folded)
    const OutfitNameVector *GetPbdNames() override; // 36, 0x60d700 (folded)
    const OutfitNameVector *GetPaccNames() override; // 37, 0xb9be90
    const CoatShapeMod *GetCoatShapeMod() override; // 38, 0x5b17f0 (folded)
    const cGZPersistResourceKey *GetSkeletonKey() override; // 39, 0x1c6e40 (folded)
    uint32_t GetFitness() override; // 40, 0x1674c0 (folded)
    uint32_t GetActiveCategory() override; // 41, 0x6f6de0 (folded)
    ResourceKeyVector *FindPartKeys(uint32_t parts, uint32_t category) override; // 42, 0xb993b0
    ResourceKeyVector *FindOverridePartKeys(uint32_t parts, uint32_t category) override; // 43, 0xb9a8e0
    bool HasPartKeys(uint32_t parts, uint32_t category, bool overrides) override; // 44, 0xb9a9e0
    cIGZUnknown *GetKeptSkinsModel() override; // 45, 0x1cc670 (folded)
    uint32_t GetPartValue(uint32_t part) override; // 46, 0xb99410
    bool HasPartFlags(uint32_t parts) override; // 47, 0xbaa250
    void SetCreator(const cGZPersistResourceKey &creator) override; // 48, 0xba69d0
    void SetProduct(uint16_t product) override; // 49, 0xba6e10
    void SetAges(uint32_t ages) override; // 50, 0x1e4d40 (folded)
    void SetGenders(uint32_t genders) override; // 51, 0x3a6450 (folded)
    void SetSpecies(uint32_t species) override; // 52, 0xba6f10
    void UpdateAllowedParts() override; // 53, 0xba6f70
    void SetStretch(float stretch) override; // 54, 0xba6f30
    void SetSkinTone(const cGZPersistResourceKey &tone) override; // 55, 0xba6ea0
    void SetHairTone(const cGZPersistResourceKey &tone) override; // 56, 0xba6be0
    void SetEyeColor(const cGZPersistResourceKey &color) override; // 57, 0xb81c80
    void SetAltEyeColor(const cGZPersistResourceKey &color) override; // 58, 0xb81970
    void SetPetBodyOption(uint32_t index, const cGZPersistResourceKey &option) override; // 59, 0xba6d00
    void SetCoatFlags(uint32_t flags) override; // 60, 0x3af6b0 (folded)
    void SetCoatLayers(const CoatLayerVector &layers) override; // 61, 0xba6d60
    void SetPsdNames(const OutfitNameVector &names) override; // 62, 0xba6de0
    void SetPbdNames(const OutfitNameVector &names) override; // 63, 0xba6cd0
    void SetPaccNames(const OutfitNameVector &names) override; // 64, 0xba6ca0
    void SetCoatShapeMod(const CoatShapeMod &mod) override; // 65, 0xba6da0
    void SetSkeletonKey(const cGZPersistResourceKey &key) override; // 66, 0xb90930 (folded)
    void SetFitness(uint32_t fitness) override; // 67, 0x3bdbd0 (folded)
    void SetValidParts(uint32_t parts) override; // 68, 0x3326e0 (folded)
    void SetActiveCategory(uint32_t category) override; // 69, 0xba6920
    void AddPartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key) override; // 70, 0xb92df0
    // 71, 0xb92e90
    void AddOverridePartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key) override;
    void AddPartKeys(uint32_t parts, uint32_t category, const ResourceKeyVector *keys) override; // 72, 0xb92d60
    void SetPartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key) override; // 73, 0xba6b10
    // 74, 0xba6c60
    void SetOverridePartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key) override;
    void SetPartKeys(uint32_t parts, uint32_t category, const ResourceKeyVector *keys) override; // 75, 0xba6ab0
    void CopyCategory(uint32_t from, uint32_t to, bool onlyAvailable, uint32_t parts) override; // 76, 0xb94920
    // 77, 0xb94a20
    void CopyPartsFrom(cITSSimOutfitData *source, uint32_t sourceCategory, uint32_t category, uint32_t parts,
        bool keepExisting) override;
    // 78, 0xb949e0
    void CopyCategoriesFrom(cITSSimOutfitData *source, uint32_t categories, uint32_t parts,
        bool keepExisting) override;
    bool RemovePartKey(uint32_t parts, uint32_t category, const cGZPersistResourceKey &key) override; // 79, 0xba2fc0
    // 80, 0xba2e90
    uint32_t RemoveMatchingPartKeys(uint32_t parts, uint32_t category,
        cIGZPersistResourceKeyFilter *filter) override;
    void ClearCategory(uint32_t category) override; // 81, 0xb93650
    void ClearPartKeys(uint32_t parts, uint32_t category) override; // 82, 0xb93670
    void ClearOverridePartKeys(uint32_t parts, uint32_t category) override; // 83, 0xb936e0
    void ClearAllPartKeys() override; // 84, 0xb934c0
    void ResetPetBodyOptions() override; // 85, 0xb93700
    void WriteToPropertySet(cIGZPropertySetString *props, ResourceKeyVector *keys) override; // 86, 0xb95470
    // 87, 0xba0580
    void ReadFromPropertySet(cIGZPropertySetString *props, const ResourceKeyVector *keys,
        cIGZPersistDBSegment *segment) override;
    void LoadSkeletonModel(nGZSceneGraph::cICompositionTreeNode **out) override; // 88, 0xb94aa0
    void SelectDefaultSkeleton() override; // 89, 0xb94cf0
    // 90, 0xba76e0
    void ApplyParts(nGZSceneGraph::cICompositionTreeNode *model, uint32_t category, uint32_t parts, bool undoFirst,
        bool neverReuse) override;
    void ApplyFitnessMorphs(nGZSceneGraph::cICompositionTreeNode *model) override; // 91, 0xba6f90
    // 92, 0xba73e0
    void ApplyDefaultParts(nGZSceneGraph::cICompositionTreeNode *model,
        nGZSceneGraph::cICompositionTreeNode *mesh) override;
    // 93, 0xb9c8c0
    void BuildPartModels(uint32_t age, uint32_t gender, OutfitModelVector *models,
        std::vector<uint32_t> *categories) override;
    // 94, 0xba6520
    void SavePartModels(OutfitModelVector *models, cIGZPersistDBSegment *segment, const char *name,
        uint32_t group) override;
    bool MergeFrom(cITSSimOutfitData *source) override; // 95, 0xb9be40
    void SelectSkinToneParts() override; // 96, 0xba70d0
    // 97, 0xba9da0
    void AttachSkin(nGZSceneGraph::cICompositionTreeNode *model, nGZSceneGraph::cICompositionTreeNode *mesh,
        nGZSceneGraph::cIShape *shape, uint32_t word, const char *name, bool replace) override;
    void RandomizeMissing(uint32_t requiredFlags, uint32_t excludedFlags) override; // 98, 0xb9d780
    // 99, 0xba3e40
    bool SaveFaceSkins(cIGZPersistDBSegment *segment, uint32_t group, bool applyLook, bool onlyOwnAge,
        const cGZPersistResourceKey *hairTone, const cGZPersistResourceKey *skinTone,
        uint32_t archetypeInstance) override;
    bool MakeForAge(uint32_t age, cITSSimOutfitData *target, bool newClothes) override; // 100, 0xb9ac90
    bool ArePartsAvailable(const ResourceKeyVector *keys) override; // 101, 0xb9aaa0
    void SetKeepSkins(bool keep) override; // 102, 0xba6930
    void SetKeptSkinsModel(cIGZUnknown *model) override; // 103, 0xba6970
    void PreloadParts(uint32_t category, uint32_t parts) override; // 104, 0xb9c110
    void CopyKeptSkinsFrom(cIGZUnknown *source) override; // 105, 0xb93810
    bool PreloadPartTextures(uint32_t category, uint32_t part) override; // 106, 0xba3490
    void UndoSkins(nGZSceneGraph::cICompositionTreeNode *node, uint32_t word) override; // 107, 0xb93300
    void VisitSkeletonNodes(nGZSceneGraph::cICompositionTreeNode *model) override; // 108, 0xba3280
    void SetContentGroup(uint32_t group) override; // 109, 0xba6f00
    void SetPartValues(uint32_t parts, uint32_t value) override; // 110, 0xba6b50
    void SetPartFlags(uint32_t parts, bool on) override; // 111, 0xba6a20
    void ClearVariantCache() override; // 112, 0xb93690
    uint16_t GetPartVariant(uint32_t category, uint32_t kind) override; // 113, 0xb99960
    bool ReplaceUnsuitableParts(uint32_t parts, uint32_t category, bool pickRandom) override; // 114, 0xb950e0
    bool ApplyMeshOverlays(uint32_t categories) override; // 115, 0xb98af0

    // 0xb93520: empties the lists of `parts` in each category of the mask. With `withConflicting`, a whole body's list takes
    // those of the separates with it, and a separate's the whole body's.
    void ErasePartKeys(uint32_t parts, uint32_t category, bool withConflicting, bool overrides);

    // 0xba6a60: every part flagged and at its default value, but for the accessories: neither.
    void ResetPartValues();

    // 0xba9fa0: the product from the content registry, by the package the outfit's key is in; a creator's outfit has none.
    void ResolveProduct();

    // 0xb9aa90
    bool IsPet() const { return (mSpecies & kPetSpecies) != 0; }

    // 0xba78d0: puts what `category` wears on one part (an OutfitPart bit) on the model, the skins there taken off first
    // when `undoFirst`; the default clothes when that fails. `neverReuse`: a kept skin is not looked for.
    void ApplyPart(nGZSceneGraph::cICompositionTreeNode *model, uint32_t category, uint32_t part, bool undoFirst,
                   bool neverReuse);

    // 0xba7d50: puts the skins of `keys` for `part` on the model; how many. `flags`: the category, and an override's value.
    __declspec(noinline) uint32_t WearParts(ResourceKeyVector *keys, nGZSceneGraph::cICompositionTreeNode *model,
                                            uint32_t flags, uint32_t part, bool neverReuse);

    // 0xba7d90 and 0xba9910: WearParts for a human and for a pet.
    __declspec(noinline) uint32_t WearHumanSkins(ResourceKeyVector *keys, nGZSceneGraph::cICompositionTreeNode *model,
                                                 uint32_t flags, uint32_t part, bool neverReuse);
    __declspec(noinline) uint32_t WearPetSkins(ResourceKeyVector *keys, nGZSceneGraph::cICompositionTreeNode *model,
                                               uint32_t flags, uint32_t part, bool neverReuse);

    // 0xb99440: the keys of what `category` wears on `part`: what overrides it, else its own list, else the part's value's
    // (GetPartValue), else the default ones when the part's flag is set or a skin is missing. They go to `out`, after those
    // there with `append`. Whether there was a list; `overridden`: it was not the category's own.
    __declspec(noinline) bool CollectWornKeys(uint32_t category, uint32_t part, bool append, ResourceKeyVector *out,
                                              bool *overridden);
    // 0xb98d50: the same for what the catalog has for this Sim there. Hair none has the outfit's tone changed to its age's.
    __declspec(noinline) bool CollectDefaultKeys(uint32_t category, uint32_t part, ResourceKeyVector *out, bool append);

    // 0xb98830: the first skin under `part`, as the interface `iid`; whether there is one.
    __declspec(noinline) bool GetSkinToneSkin(uint32_t part, uint32_t iid, void **out);

    // 0xb990b0: the texture shown where a material names none: that of the default skin tone for this kind of Sim.
    __declspec(noinline) const char *GetMannequinTexture();

    // 0xba6630: keeps the skin on the model under its resource's key, for when it is taken off (SetKeepSkins
    // and SetKeptSkinsModel); the one taken off first goes when there are too many.
    __declspec(noinline) void KeepSkin(nGZSceneGraph::cISkinExtension *skin, const cGZPersistResourceKey &key);
    // 0xba7cb0: puts the kept skin of that key on the model again; whether there was one.
    __declspec(noinline) bool ReuseKeptSkin(nGZSceneGraph::cICompositionTreeNode *model, const cGZPersistResourceKey &key);
    // 0xba7b80: does so, unless a model has it.
    __declspec(noinline) static void __stdcall PutOnKeptSkin(nGZSceneGraph::cICompositionTreeNode *model, KeptSkin *kept);

    // 0xb93ac0 and 0xb94650: CopyFrom's part that is different for a human and for a pet.
    __declspec(noinline) void CopyHumanPartsFrom(cITSSimOutfitData *source, uint32_t what);
    __declspec(noinline) void CopyPetPartsFrom(cITSSimOutfitData *source, uint32_t what);

    // 0xb982a0: hair of the family of `hair` for `category` at that age, any other when it has none. `match` goes in as the
    // one found for another category (zero: none), which stays when it fits. Whether there is any.
    __declspec(noinline) bool FindMatchingHair(const cGZPersistResourceKey &hair, uint32_t age, uint32_t category,
                                               cGZPersistResourceKey *match);
    // 0xb98960: random hair for that age.
    __declspec(noinline) bool PickRandomHair(uint32_t age, cGZPersistResourceKey *hair);

    // 0xb9d7b0 and 0xb9f380: RandomizeMissing for a human and for a pet.
    __declspec(noinline) void RandomizeHuman(uint32_t requiredFlags, uint32_t excludedFlags);
    __declspec(noinline) void RandomizePet(uint32_t requiredFlags, uint32_t excludedFlags);

    // 0xba53d0: SavePartModels for one model: stores it, its shapes, meshes and materials in the package under names that
    // begin with `name`.
    __declspec(noinline) void SavePartModel(nGZSceneGraph::cIResourceNode *model, cIGZPersistDBSegment *segment,
                                            const char *name, uint32_t group);

    // 0xbaa020: takes the skin off its model. One of the kept ones (mKeptSkins) keeps its extensions there, to be put on
    // again.
    void TakeOffSkin(nGZSceneGraph::cISkinExtension *skin);

    // 0xb92ec0: puts the shape in the model's shape node, when it has one.
    __declspec(noinline) void AddShapeTo(nGZSceneGraph::cICompositionTreeNode *model, nGZSceneGraph::cIShape *shape);

    // 0xba30b0: removes the model's first skin of that name (case-blind); whether there was one.
    __declspec(noinline) bool RemoveSkinNamed(nGZSceneGraph::cICompositionTreeNode *model, const cRZString &name);

private:
    // ReadFromPropertySet's steps for a pet.
    class PropertyReader;
    void ReadPetBodyOptions(PropertyReader &reader);
    void ReadCoat(PropertyReader &reader);
    // SetKey's and SetGroup's end: the content group follows the key's group.
    void UpdateContentGroup();
    // The skeleton's model as the resource everyone shares, the default skeleton chosen first when there is none yet.
    bool GetSkeletonResource(void **out);
    // PreloadParts for one skin worn: its model and materials, and those of the skin under it that match.
    void PreloadSkin(ifaces::cITSPersistSystem *persist, const cGZPersistResourceKey &key, uint32_t category, uint32_t part);
    // The keys of the skin under `part` (under any of the clothes, for clothes), or null.
    ResourceKeyVector *FindSkinTonePartKeys(uint32_t part);
    bool DoPartsFit(const ResourceKeyVector &keys, uint32_t part, uint32_t category);
    // PreloadPartTextures for the materials the skin gives its model, and those of the skin under it that match. False when
    // one is not loaded.
    bool PreloadOverrideTextures(ifaces::cITSPersistSystem *persist, cIGZPersistResourceManager *manager,
                                 const MaterialOverrideList &materials, uint32_t part);
    // Of a whole body and separates, which the Sim wears in `category`.
    bool WearsWholeBody(uint32_t category);
    // GetPartVariant's answers before they are remembered.
    uint16_t FindFaceOverlay(uint32_t category, uint32_t kind);
    bool HasFlaggedHair(uint32_t category);
    uint16_t &CachedVariant(uint32_t category, uint32_t kind);
    // SaveFaceSkins' first steps: the body part system given the outfit's look; its face stored for editing.
    void ApplyLook(uint32_t group);
    bool SaveArchetype(cIGZPersistDBSegment *segment, uint32_t group, uint32_t instance);
    // BuildPartModels for a human and for a pet, from the undressed model.
    void BuildHumanModels(nGZSceneGraph::cIResourceNode *undressed, uint32_t age, uint32_t gender, OutfitModelVector *models,
                          std::vector<uint32_t> *categories);
    void BuildPetModels(nGZSceneGraph::cIResourceNode *undressed, uint32_t age, uint32_t gender, OutfitModelVector *models,
                        std::vector<uint32_t> *categories);
    // The categories in which the accessories of `family` are worn.
    uint32_t FindAccessoryCategories(const cGZPersistResourceKey &family);
    // WearHumanSkins and WearPetSkins: the skin's model put on `model` as a skin extension, or the one there already; null
    // when there is no such model or the skin is not one for `flags`.
    nGZSceneGraph::cISkinExtension *PutOnSkin(cITSSkinEntry *skin, nGZSceneGraph::cICompositionTreeNode *model, uint32_t flags);
    // The textures of the materials the skin's own shapes name.
    void BuildSkinTextures(nGZSceneGraph::cISkinExtension *skin);
    void BindFaceMaterials(nGZSceneGraph::cISkinExtension *skin, const MaterialOverrideList &materials);
    // CopyFrom's steps for a human.
    void CopySkinToneFrom(cITSSimOutfitData *source);
    void CopyHairFrom(cITSSimOutfitData *source);
    void CopyClothesFrom(cITSSimOutfitData *source);
    void CopyOverrideKeysFrom(cITSSimOutfitData *source, uint32_t part, uint32_t category);
    // MakeForAge's steps: the skins stored with the outfit (its own face and body), the hair, the overlays on its skin.
    bool GiveStoredSkins(cITSSimOutfitData *target);
    void GiveHair(cITSSimOutfitData *target, uint32_t age);
    void GiveNakedOverlays(cITSSimOutfitData *target);

public:
    // GetMannequinTexture's answers, by (ages << 16) | (genders << 8) | species.
    std::map<uint32_t, cRZString> mMannequinTextures; // +0x00c
    std::map<uint32_t, uint16_t> mVariantCache;    // +0x014  GetPartVariant's answers, by (category << 16) | kind
    uint32_t mRefCount = 0;                        // +0x01c
    cGZPersistResourceKey mKey{};                  // +0x020
    cGZPersistResourceKey mSkeletonKey{};          // +0x030
    uint32_t mFitness = 0;                         // +0x040
    uint32_t mValidParts = kAllAspects;            // +0x044
    uint32_t mAges = 0;                            // +0x048
    uint32_t mGenders = 0;                         // +0x04c
    uint32_t mSpecies = kSpeciesHuman;             // +0x050  0: a human (GetSpecies)
    uint32_t mAllowedParts = kHumanParts;          // +0x054
    float mStretch = 1.0f;                         // +0x058  the height of the Sim's skeleton
    cGZPersistResourceKey mSkinTone{};             // +0x05c
    cGZPersistResourceKey mHairTone{};             // +0x06c
    cGZPersistResourceKey mEyeColor{};             // +0x07c
    cGZPersistResourceKey mAltEyeColor{};          // +0x08c
    cGZPersistResourceKey mPetBodyOptions[kPetBodyOptionCount] = {}; // +0x09c
    uint32_t mCoatFlags = 1;                       // +0x0bc
    CoatLayerVector mCoatLayers;                   // +0x0c0
    // Names listed as "psd", "pbd" and "pacc" in the property set.
    OutfitNameVector mPsdNames;                    // +0x0cc
    OutfitNameVector mPbdNames;                    // +0x0d8
    OutfitNameVector mPaccNames;                   // +0x0e4
    CoatShapeMod mCoatShapeMod;                    // +0x0f0
    OutfitPartKeyMap mPartKeys;                    // +0x114
    OutfitPartKeyMap mOverridePartKeys;            // +0x11c
    // The model whose skins are kept when taken off (SetKeptSkinsModel) and those skins, by
    // the skin resource's key.
    cRZAutoRefCount<cIGZUnknown> mKeptSkinsModel;  // +0x124
    KeptSkinMap mKeptSkins;                        // +0x128
    uint32_t mActiveCategory = kCategoryCasual1;   // +0x130
    uint32_t mContentGroup = 0;                    // +0x134
    cGZPersistResourceKey mCreator{};              // +0x138  zero: the game's own
    uint16_t mProduct = 0xffff;                    // +0x148
    bool mProductUnresolved = true;                // +0x14a  GetProduct asks the content registry first
    bool mKeepSkins = false;                       // +0x14b  KeepSkin does
    alignas(4) bool mWearOverrides = true;       // +0x14c  override part keys go before the outfit's own
    // What a part shows when the outfit has no key of its own for it (CollectWornKeys, 0xb99440): with its flag, the
    // catalogue's default skins; its value is the category whose keys it takes instead, 0x80 (the skin tone's) when
    // reset.
    uint32_t mPartFlags;                           // +0x150
    uint32_t mPartValues[kOutfitPartCount];        // +0x154
};
static_assert(sizeof(cTSSimOutfitData) == 0x18c, "cTSSimOutfitData size");
static_assert(offsetof(cTSSimOutfitData, mMannequinTextures) == 0xc, "cTSSimOutfitData layout: after three vtables");
static_assert(offsetof(cTSSimOutfitData, mVariantCache) == 0x14, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mKey) == 0x20, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mFitness) == 0x40, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mSpecies) == 0x50, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mPetBodyOptions) == 0x9c, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mCoatLayers) == 0xc0, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mCoatShapeMod) == 0xf0, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mPartKeys) == 0x114, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mKeptSkins) == 0x128, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mActiveCategory) == 0x130, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mCreator) == 0x138, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mProductUnresolved) == 0x14a, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mKeepSkins) == 0x14b, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mWearOverrides) == 0x14c, "cTSSimOutfitData layout");
static_assert(offsetof(cTSSimOutfitData, mPartValues) == 0x154, "cTSSimOutfitData layout");

} // namespace nTSCASCore
