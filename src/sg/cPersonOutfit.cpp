// What nTSSG::cPerson wears and how it ages (lane 261223zzf). A character's file keeps one outfit (an
// nTSCASCore::cTSSimOutfitData with the clothes of every category); the person wears a copy of it, and what changes the
// look for good changes both. See sg/cPerson.h.
#include "sg/cPerson.h"

#include "cas/BodyPartIds.h"
#include "cas/OutfitHelpers.h"
#include "cas/cTSBinCatalog.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinBase.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cChoreoHandlerLoco.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cObjectModel.h" // FindEffectsExtension
#include "sg/cPersonInternals.h"
#include "sg/cSGResource.h"
#include "sg/cSceneManager.h"
#include "sg/cShadow.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ts/cITSEffectsExtension.h"
#include "ts/cITSGameStateController.h"
#include "ts/cTSFamily.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSSimDNA.h"            // SkinKeyToText
#include "ui/ClothingDialogShared.h" // OutfitCategoryOfIndex
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <map>
#include <vector>

namespace nTSSG {

using namespace person;
using namespace nTSCASCore;
using nGZSceneDBAnim::cIChoreoHandlerLoco;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIShape;

namespace {

using Outfit = cITSSimOutfitData;
using OutfitRef = cRZAutoRefCount<Outfit>;
using SegmentRef = cRZAutoRefCount<cIGZPersistDBSegment>;
using PersonRef = cRZAutoRefCount<ifaces::cITSPerson>;

constexpr uint32_t kOutfitClassId = cTSSimOutfitData::kClassId; // a resource's type too
constexpr uint32_t kCharacterOutfitInstance = 1;                // the one outfit of a character's file
constexpr uint32_t kLotOutfitResource = 0xb0858c5f;             // the outfits kept with a lot
constexpr uint32_t kBufferIid = 0x20732180;                     // cIGZBuffer
constexpr uint32_t kSegmentIid = 0x656b8f0c;                    // cIGZPersistDBSegment
constexpr uint32_t kMeshIid = 0xe519c92c;                       // the tree a skin's mesh is read as
constexpr const char *kFaceSubset = "face";

constexpr uint32_t kOutfitSavedMessage = 0xe4; // a character is back in the clothes of its file
constexpr uint32_t kAgeChangedMessage = 0x97;

// Ages as person data 0x3a counts them.
constexpr int32_t kYoungAdultCode = -1;
constexpr int32_t kBabyCode = 0;
constexpr int32_t kToddlerCode = 2;
constexpr int32_t kChildCode = 3;
constexpr int32_t kTeenCode = 0x10;
constexpr int32_t kAdultCode = 0x13;
constexpr int32_t kElderCode = 0x33;

ifaces::cITSPersistSystem *Persist()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}
cITSCASSystem *CASSystem() { return CachedService<cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>(); }

// ---- the outfit stored in a character's file ----
uint32_t GroupOf(ifaces::TokenObjectInfo *character)
{
    return static_cast<cITSObjectFileRef *>(character->GetFileRef())->GetGroup();
}
cGZPersistResourceKey StoredKeyOf(ifaces::TokenObjectInfo *character)
{
    return {kOutfitClassId, GroupOf(character), kCharacterOutfitInstance, 0};
}
// Null when there is no such outfit.
OutfitRef LoadOutfit(const cGZPersistResourceKey &key)
{
    OutfitRef outfit;
    GetResource(Persist(), &key, Outfit::kInterfaceId, outfit);
    return outfit;
}
OutfitRef StoredOutfitOf(ifaces::TokenObjectInfo *character) { return LoadOutfit(StoredKeyOf(character)); }

SegmentRef SegmentOf(Outfit *outfit)
{
    SegmentRef segment;
    const cGZPersistResourceKey key = outfit->GetKey();
    Persist()->GetResourceManager()->FindSegmentWithKey(&key, segment.AsPPVoid());
    return segment;
}
// `segment` null: the persist system finds the place.
void Save(Outfit *outfit, cIGZPersistDBSegment *segment)
{
    Persist()->SaveResource(As<ifaces::cIGZPersistResource>(outfit), segment);
}

OutfitRef NewOutfit()
{
    OutfitRef outfit;
    GZCOM()->GetClassObject(kOutfitClassId, Outfit::kInterfaceId, outfit.AsPPVoid());
    return outfit;
}

// ---- the person ----
// The simulator's person, counted; null while the body stands for nobody.
PersonRef PersonOf(cIObject *node)
{
    PersonRef person;
    node->QueryEdithObject(kSimPersonIid, person.AsPPVoid());
    return person;
}
ifaces::TokenObjectInfo *CharacterOf(ifaces::cITSPerson *person) { return person->GetSimObject()->GetObjectInfo(); }

void SetSpecialOutfit(ifaces::cITSPerson *person, uint32_t id)
{
    SetDataOf(person, kSpecialOutfitLowData, id);
    SetDataOf(person, kSpecialOutfitHighData, static_cast<uint32_t>(static_cast<int32_t>(id) >> 16));
}

void Send(cRZMessage2Standard *message)
{
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message);
}

// ---- special outfits (person data 0x77 / 0x78) ----
// The lot's own outfits are numbered in 15 bits; any other id is a character's.
bool IsLotOutfit(uint32_t specialId) { return specialId != 0 && (specialId & 0x7fff) == specialId; }

uint32_t LotGroup()
{
    return static_cast<cITSGameStateController *>(GetGameStateController())->GetCurrentLotGroupId();
}

// Null when the lot has none of that number, or has it for other ages or genders than the outfit worn.
OutfitRef LotOutfit(uint32_t number, Outfit *worn)
{
    OutfitRef outfit = LoadOutfit({kOutfitClassId, LotGroup(), number, kLotOutfitResource});
    if (!outfit) return outfit;
    const bool rightAge = outfit->GetAges() == 0 || (worn->GetAges() & outfit->GetAges()) != 0;
    const bool rightGender = outfit->GetGenders() == 0 || (worn->GetGenders() & outfit->GetGenders()) != 0;
    if (!rightAge || !rightGender) outfit = nullptr;
    return outfit;
}

bool HasClothes(Outfit *outfit, uint32_t category)
{
    return (outfit->HasPartKeys(kPartTop, category, false) && outfit->HasPartKeys(kPartBottom, category, false)) ||
           outfit->HasPartKeys(kPartBody, category, false);
}

// ---- ages ----
struct Age {
    int32_t code;       // for person data 0x3a
    uint32_t outfitAge; // an OutfitAge
};
// The simulator's age code of primitive 0x75; false for one that is no age.
bool AgeOfStage(uint32_t stage, Age &age)
{
    switch (stage) {
    case 0: age = {kAdultCode, kAgeAdult}; return true;
    case 1: age = {kChildCode, kAgeChild}; return true;
    case 2: age = {kToddlerCode, kAgeToddler}; return true;
    case 3: age = {kTeenCode, kAgeTeen}; return true;
    case 4: age = {kElderCode, kAgeElder}; return true;
    case 0xd: age = {kBabyCode, kAgeBaby}; return true;
    case 0xe: age = {kYoungAdultCode, kAgeYoungAdult}; return true;
    default: return false;
    }
}

// The outfits' bit for an age in person data 0x3a; 0 for a human baby, who has no body of this kind.
uint32_t OutfitAgeOf(int32_t age, bool human)
{
    const uint32_t grown = age < kElderCode ? kAgeAdult : kAgeElder;
    if (!human) return age < kToddlerCode ? kAgeBaby : grown;
    if (age == kYoungAdultCode) return kAgeYoungAdult;
    if (age < kToddlerCode) return 0;
    if (age < kChildCode) return kAgeToddler;
    if (age < kTeenCode) return kAgeChild;
    if (age < kAdultCode) return kAgeTeen;
    return grown;
}

// The body part system's kind for an outfit's age; false for ages it has no face for.
bool FaceKindOf(uint32_t ages, uint32_t &kind)
{
    switch (ages) {
    case kAgeToddler: kind = 0; return true;
    case kAgeChild: kind = 1; return true;
    case kAgeTeen: kind = 2; return true;
    case kAgeAdult: kind = 3; return true;
    case kAgeElder: kind = 4; return true;
    case kAgeYoungAdult: kind = 7; return true;
    default: return false;
    }
}

// ---- the face ----
// A shape that shows a face, and the material it has in its file.
struct FaceShape {
    cRZAutoRefCount<cIShape> shape;
    cRZString material;
};

// The first shape of the skin's mesh with a material on its "face"; `face` stays as it is when there is none.
void FindFaceIn(const cGZPersistResourceKey &skinKey, FaceShape &face)
{
    cRZAutoRefCount<cITSSkinEntry> skin;
    if (!GetSkin(Persist(), &skinKey, skin)) return;
    const cGZPersistResourceKey meshKey = skin->GetResourceKey();
    cRZAutoRefCount<cICompositionTreeNode> mesh;
    if (!GetResource(Persist(), &meshKey, kMeshIid, mesh)) return;
    auto *const shapes = As<nGZSceneGraph::cIShapeRefNode>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(mesh.Get()));
    if (!shapes) return;
    const nGZSceneGraph::cShapeRange range = shapes->GetShapes();
    for (cIShape **shape = range.mFirst; shape != range.mEnd; ++shape) {
        const char *const material = (*shape)->MaterialNameOf(kFaceSubset);
        if (!material || !*material) continue;
        (*shape)->QueryInterface(cIShape::kIid, face.shape.AsPPVoid());
        face.material = material;
        return;
    }
}

// The hair of `family` by the category (a bit) it is worn in; of two for one category the later.
std::map<uint32_t, cITSSkinEntry *> HairByCategory(const SkinPtrVector &hair, const cGZPersistResourceKey &family)
{
    std::map<uint32_t, cITSSkinEntry *> byCategory;
    for (void *const found : hair) {
        auto *const entry = static_cast<cITSSkinEntry *>(found);
        if (!IsSameId(*entry->GetFamily(), family)) continue;
        for (uint32_t bit = 0; bit < kOutfitCategoryCount; ++bit) {
            const uint32_t category = 1u << bit;
            if (entry->GetCategory() & category) byCategory[category] = entry;
        }
    }
    return byCategory;
}

void WearHair(Outfit *outfit, uint32_t category, cITSSkinEntry *hair)
{
    outfit->ClearOverridePartKeys(kPartHair, category);
    outfit->AddOverridePartKey(kPartHair, category, hair->GetSkinEntryBase()->GetKey());
}

// ---- pictures ----
// The UI's thumbnails, kept up to date for the character when its look changes.
class Thumbnails {
public:
    // A picture of the character's sim; `properties` (may be null) the outfit to draw it in.
    void Take(uint32_t characterId, cIGZUnknown *properties)
    {
        auto *const service = static_cast<cITSUIThumbnailService *>(mUI->GetService3());
        cRZAutoRefCount<cIGZUnknown> picture;
        if (properties)
            service->GetSimThumbnailWithProperties(characterId, kBufferIid, picture.AsPPVoid(), properties);
        else
            service->GetSimThumbnail(characterId, kBufferIid, picture.AsPPVoid());
    }

private:
    cRZAutoRefCount<cITSUIServiceManager> mUI =
        SystemService<cITSUIServiceManager>(cTSUIServiceManager::kServiceId, 0xebd09b07);
};

// What the person holds or carries, put down while its body is made again.
class HeldObjects {
public:
    explicit HeldObjects(ifaces::cTSObject *holder) : mHolder(holder), mObjects(holder->GetSlotCount())
    {
        for (int32_t slot = 0; slot < Count(); ++slot) {
            mObjects[slot] = holder->GetSlotObject(slot);
            if (mObjects[slot]) mObjects[slot]->RemoveFromContainerSlot(0, 0);
        }
    }
    void PutBack()
    {
        for (int32_t slot = 0; slot < Count(); ++slot) {
            if (mObjects[slot]) mObjects[slot]->PutInContainerSlot(mHolder, slot, 1);
        }
    }

private:
    int32_t Count() const { return static_cast<int32_t>(mObjects.size()); }

    ifaces::cTSObject *mHolder;
    std::vector<cRZAutoRefCount<ifaces::cTSObject>> mObjects;
};

} // namespace

// ---- the packages ----
namespace person {

// 0x28a630
BinCatalogRef::BinCatalogRef()
{
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(0x0c4f252f, 0x2c4f2954, AsPPVoid());
}

cFaceFilter::cFaceFilter(uint32_t age) : mAge(age), mPersist(Persist()) {}
cFaceFilter::~cFaceFilter() = default;

// 0x28cf20
bool cFaceFilter::IsKeyIncluded(const uint32_t *key)
{
    constexpr uint32_t kFaceSkinType = 0xebcf3e27;
    if (mFound || key[0] != kFaceSkinType) return false;
    cRZAutoRefCount<cITSSkinEntryBase> skin;
    GetResource(mPersist, reinterpret_cast<const cGZPersistResourceKey *>(key), cITSSkinEntryBase::kInterfaceId, skin);
    mFound = skin && skin->GetAge() == mAge;
    return mFound;
}

// 0x28cc00
bool __cdecl HasFaceSkins(const cGZPersistResourceKey *key, uint32_t age)
{
    SegmentRef segment;
    Persist()->FindSegment(key, kSegmentIid, segment.AsPPVoid());
    if (!segment) return false;
    cFaceFilter filter(age);
    cIGZPersistResourceKeyList keys;
    return segment->GetResourceKeyList(&keys, &filter) != 0;
}

// 0x28b000
bool __cdecl MayBeSaved(cITSSimOutfitData *outfit)
{
    constexpr uint32_t kGameContentKind = 2;
    if (!outfit) return false;
    SegmentRef segment = SegmentOf(outfit);
    if (!segment) {
        const cGZPersistResourceKey key = outfit->GetKey();
        Persist()->FindSegment(&key, kSegmentIid, segment.AsPPVoid());
    }
    if (!segment) return false;
    cRZAutoRefCount<cITSPersistDBSegment> package;
    segment->QueryInterface(cITSPersistDBSegment::kIid, package.AsPPVoid());
    return Persist()->IsSegmentWritable(As<ifaces::cIGZPersistDBSegment>(segment.Get())) &&
           (!package || package->GetKind() != kGameContentKind);
}

} // namespace person

// ---- putting clothes on ----
// 0x28e4a0
void cPerson::ReapplyOutfit()
{
    const PersonRef person = PersonOf(Node());
    const int32_t index = SignedDataOf(person.Get(), kOutfitIndexData);
    const uint32_t low = DataOf(person.Get(), kSpecialOutfitLowData);
    const uint32_t high = DataOf(person.Get(), kSpecialOutfitHighData);
    uint32_t special = high << 16 | low;
    if (special == 0) special = static_cast<uint32_t>(SignedDataOf(person.Get(), kDefaultSpecialOutfitData));
    static_cast<cIPerson *>(this)->ChangeOutfit(index, true, special, 0, true);
}

// 0x28dee0
void cPerson::PreloadOutfit(uint32_t index)
{
    if (!mOutfit) return;
    mOutfit->SetKeepSkins(true);
    mOutfit->PreloadParts(OutfitCategoryOfIndex(index), 0);
}

// 0x28b950
void cPerson::DropKeptSkins()
{
    if (mOutfit) mOutfit->SetKeptSkinsModel(nullptr);
}

void cPerson::ShowOutfitParts(uint32_t category, uint32_t parts)
{
    mOutfit->ApplyParts(Node(), category, parts, true, false);
    mShapeRef = nullptr;
}

void cPerson::CopyStoredOutfit(ifaces::cITSPerson *person, Outfit *stored, bool again)
{
    if (mOutfit && !again) return;
    const bool first = !mOutfit;
    if (first) mOutfit = NewOutfit();
    mOutfit->SetSpecies(first ? person->BodyKind() : stored->GetSpecies());
    mOutfit->SetValidParts(kAspectSpecies);
    mOutfit->MergeFrom(stored);
    if (first) {
        mOutfit->SetKeptSkinsModel(mSkeletonModel.Get());
        mOutfit->CopyKeptSkinsFrom(stored);
    }
    SetSpecialOutfit(person, 0);
}

void cPerson::AddSpecialOutfit(ifaces::cITSPerson *person, Outfit *stored, uint32_t specialId, uint32_t category)
{
    const uint32_t characterId = CharacterOf(person)->GetDataId();
    const bool lotOutfit = IsLotOutfit(specialId);
    const OutfitRef special =
        lotOutfit ? LotOutfit(specialId, mOutfit.Get())
                  : OutfitRef(static_cast<Outfit *>(CASSystem()->PickRandomOutfit(specialId, characterId, mOutfit->GetAges(),
                                                                                  mOutfit->GetGenders())));
    if (!special) return;
    mOutfit->MergeFrom(special.Get());
    // The lot's clothes are the character's own from now on, in this category.
    if (lotOutfit) stored->CopyCategoriesFrom(mOutfit.Get(), category, kAllParts, false);
    SetSpecialOutfit(person, lotOutfit || specialId == characterId ? 0 : specialId);
}

// 0x28b160
void cPerson::ChangeOutfit(uint32_t index, bool useSpecial, uint32_t specialId, int16_t parts, bool reset)
{
    // UNKNOWN: whose character this is: an animal to the simulator that wears a human's outfit (0x28b160 tests the id).
    constexpr uint32_t kDressedAnimalCharacter = 0x51bfb2cd;

    const PersonRef person = PersonOf(Node());
    ifaces::TokenObjectInfo *const character = CharacterOf(person.Get());
    if (!character) return;

    const cRZAutoRefCount<nGZSceneGraph::cITSEffectsExtension> effects(FindEffectsExtension(Node()));
    if (effects) effects->Unbind();

    // ORIGINAL-BUG: without a stored outfit, and without clothes in the category below, the effects stay unbound from the
    // body.
    const OutfitRef stored = StoredOutfitOf(character);
    if (!stored) return;
    if (index == 0 && MayBeSaved(stored.Get())) {
        const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(kOutfitSavedMessage);
        message->SetData1(character->GetDataId());
        Send(message.Get());
    }

    CopyStoredOutfit(person.Get(), stored.Get(), reset);
    const uint32_t category = OutfitCategoryOfIndex(index);
    if (category == kCategoryTryOn) { // clothes are tried on under the everyday hair
        const cGZPersistResourceKey hair = mOutfit->FindPartKeys(kPartHair, kCategoryCasual1)->at(0);
        mOutfit->ClearPartKeys(kPartHair, kCategoryTryOn);
        mOutfit->SetPartKey(kPartHair, kCategoryTryOn, hair);
    }
    if (useSpecial && specialId != 0) AddSpecialOutfit(person.Get(), stored.Get(), specialId, category);
    if ((parts == 0 || parts == -1) && !HasClothes(mOutfit.Get(), category)) return;

    mOutfit->SetContentGroup(GroupOf(character));
    ShowOutfitParts(category, static_cast<uint32_t>(static_cast<int32_t>(parts)));
    Node()->UpdateLayerTags();
    if (!person->IsHuman() && mOutfit->GetSpecies() == kSpeciesHuman && character->GetDataId() == kDressedAnimalCharacter) {
        nGZSceneGraph::UndoSkinsWithWord(Node(), kSkinWordEars);
        nGZSceneGraph::UndoSkinsWithWord(Node(), kSkinWordTail);
    }

    cIPerson *const self = this;
    if (parts == 0 || (parts & kPartHair) != 0) self->StartDynamics();
    self->ApplyMorphs();

    mOutfitIndex = static_cast<int32_t>(index);
    mSpecialOutfitId = static_cast<int32_t>(specialId);
    SetDataOf(person.Get(), kOutfitIndexData, index);
    if (cIShadow *const shadow = Node()->GetShadow(); shadow && !shadow->IsShown()) shadow->Show();
    if (effects) effects->Bind();
    mOutfit->SetKeepSkins(false);
}

// ---- changes to the stored outfit ----
// 0x28ee10
void cPerson::WearOverrideHair(const cGZPersistResourceKey *family)
{
    const auto catalog = SystemService<cITSSkinCatalog>(0x4bcf1bb0, 0x0bcf1b58);
    const PersonRef person = PersonOf(Node());
    ifaces::TokenObjectInfo *const character = CharacterOf(person.Get());
    if (!character) return;
    const OutfitRef stored = StoredOutfitOf(character);
    if (!stored) return;
    const SegmentRef segment = SegmentOf(stored.Get());
    if (!segment) return;

    SkinPtrVector hair;
    catalog->FindType1(&hair, static_cast<uint8_t>(stored->GetAges()), static_cast<uint8_t>(stored->GetGenders()),
                       AsSkinKey(stored->GetSkinTone()), AsSkinKey(stored->GetHairTone()),
                       static_cast<uint8_t>(stored->GetSpecies()), kPartHair, 0xffff, nullptr);
    if (hair.empty()) return;

    stored->ClearVariantCache();
    for (const auto &[category, entry] : HairByCategory(hair, *family)) {
        WearHair(stored.Get(), category, entry);
        if (mOutfit) WearHair(mOutfit.Get(), category, entry);
    }
    if (MayBeSaved(stored.Get())) Save(stored.Get(), segment.Get());
    static_cast<cIPerson *>(this)->ChangeOutfit(mOutfitIndex, true, mSpecialOutfitId, 0, false);
}

// 0x28e230
void cPerson::ClearOverrideHair()
{
    const PersonRef person = PersonOf(Node());
    ifaces::TokenObjectInfo *const character = CharacterOf(person.Get());
    if (!character) return;
    const OutfitRef stored = StoredOutfitOf(character);
    if (!stored) return;
    const SegmentRef segment = SegmentOf(stored.Get());
    if (!segment) return;

    stored->ClearVariantCache();
    stored->ClearOverridePartKeys(kPartHair, kAllCategories);
    if (MayBeSaved(stored.Get())) Save(stored.Get(), segment.Get());
    if (mOutfit) mOutfit->ClearOverridePartKeys(kPartHair, kAllCategories);
    static_cast<cIPerson *>(this)->ChangeOutfit(mOutfitIndex, true, mSpecialOutfitId, 0, false);
}

// 0x290cb0
void cPerson::UpdateFitness()
{
    constexpr uint32_t kFitBit = 0x10, kFatBit = 1;
    constexpr uint32_t kNormal = 0, kFit = 1;

    cIPerson *const self = this;
    ifaces::cITSPerson *const person = self->GetSimPerson();
    ifaces::TokenObjectInfo *const character = CharacterOf(person);
    if (!character) return;
    const OutfitRef stored = StoredOutfitOf(character);
    if (!stored || !SegmentOf(stored.Get())) return;

    const uint32_t shape = DataOf(person, kFitnessData);
    const uint32_t fitness = (shape & kFitBit) ? kFit : (shape & kFatBit) ? kFitnessFat : kNormal;
    if (stored->GetFitness() == fitness) return;
    stored->SetFitness(fitness);
    stored->SelectSkinToneParts();
    if (MayBeSaved(stored.Get())) Save(stored.Get(), nullptr);
    if (!mOutfit) return;
    mOutfit->SetFitness(fitness);
    mOutfit->SelectSkinToneParts();
    ShowOutfitParts(OutfitCategoryOfIndex(mOutfitIndex), 0);
    self->ApplyMorphs();
}

// 0x28e720
void cPerson::ToggleFaceOverlay(const cGZPersistResourceKey *guid, bool on)
{
    const auto bodyParts = SystemService<cITSCASBodyPartSystem>(0xeb7d6513, 0xcb7d64f8);
    const PersonRef person = PersonOf(Node());
    ifaces::TokenObjectInfo *const character = CharacterOf(person.Get());
    if (!character) return;
    const OutfitRef stored = StoredOutfitOf(character);
    if (!stored) return;
    stored->ClearVariantCache();
    const SegmentRef segment = SegmentOf(stored.Get());
    if (!segment) return;
    const ResourceKeyVector *const faceKeys = stored->FindPartKeys(kPartFace, kCategoryCasual1);
    if (!faceKeys) return;

    FaceShape face;
    for (const cGZPersistResourceKey &key : *faceKeys) FindFaceIn(key, face);
    if (!face.shape || face.material.Strlen() == 0 || person->BodyKind() != kSpeciesHuman) return;

    bodyParts->SetAge(1);
    bodyParts->ApplyOutfitProperties(face.material.ToChar(), 1);
    const uint32_t female = stored->GetGenders() == 1;
    uint32_t kind;
    if (!FaceKindOf(stored->GetAges(), kind)) return;
    GZServiceString overlay;
    SkinKeyToText(guid, &overlay);
    if ((bodyParts->IsGuidApplied(kind, female, overlay.c_str()) != 0) == on) return;

    bodyParts->ApplyGuidText(overlay.c_str(), on, 0);
    if (!bodyParts->RebuildPartMaterials(kind, female, 0, 1)) return;
    auto *const part = static_cast<cIShape *>(bodyParts->GetPart(kind, female, kBodyPartFace));
    const char *const material = bodyParts->CreateSkinMaterial(part->MaterialNameOf(kFaceSubset), segment.Get(), nullptr,
                                                               stored->GetKey().group, 1);
    if (material) face.shape->BindMaterial(material, kFaceSubset);
    face.shape->GetResource()->SetFlag(1);
    face.shape->GetResource()->SubmitKeyToService();
    if (mOutfit) ShowOutfitParts(OutfitCategoryOfIndex(mOutfitIndex), kPartFace);
}

// 0x28b9a0
void cPerson::SaveOutfit()
{
    if (!mOutfit) return;
    const PersonRef person = PersonOf(Node());
    ifaces::TokenObjectInfo *const character = CharacterOf(person.Get());
    if (!character) return;
    cGZPersistResourceKey key = StoredKeyOf(character);
    if (const OutfitRef stored = LoadOutfit(key)) {
        if (!MayBeSaved(stored.Get())) return;
        Persist()->DeleteResource(&key);
        stored->MergeFrom(mOutfit.Get());
        Save(stored.Get(), nullptr);
        return;
    }
    // The character's first: the outfit worn becomes the stored one, and the next change of clothes makes a new copy.
    mOutfit->SetKey(key);
    if (!MayBeSaved(mOutfit.Get())) return;
    Save(mOutfit.Get(), nullptr);
    mOutfit = nullptr;
}

// 0x290ab0
bool cPerson::RegenerateOutfit()
{
    constexpr uint32_t kMakeFaceJob = 0xb;

    cITSCASSystem *const cas = CASSystem();
    cITSCASBodyPartSystem *const bodyParts = BodyPartSystem();
    const PersonRef person = PersonOf(Node());
    if (!cas || !Persist() || !bodyParts || !person) return false;
    ifaces::TokenObjectInfo *const character = CharacterOf(person.Get());
    const OutfitRef stored = StoredOutfitOf(character);
    if (!stored) return false;
    cas->ShowFace(stored.Get(), 1);
    bodyParts->SaveSnapshot(static_cast<int32_t>(character->GetDataId()));
    if (!cas->RunOutfitJob(character->GetDataId(), kMakeFaceJob, nullptr, nullptr, 0)) return false;
    ReapplyOutfit();
    return true;
}

// ---- growing up ----
// 0x28bb20
void cPerson::PrepareForAge(int32_t age)
{
    const PersonRef person = PersonOf(Node());
    if (!person) return;
    ifaces::TokenObjectInfo *const character = CharacterOf(person.Get());
    if (!character || !character->GetFileRef()) return;
    const OutfitRef stored = StoredOutfitOf(character);
    if (!stored) return;
    const uint32_t outfitAge = OutfitAgeOf(age, person->IsHuman());
    if (outfitAge == 0 || (mNextAgeOutfit && mNextAgeOutfit->GetAges() == outfitAge)) return;

    mNextAgeOutfit = NewOutfit();
    stored->MakeForAge(outfitAge, mNextAgeOutfit.Get(), true);
    mNextAgeOutfit->SetGroup(GroupOf(character));
    const int32_t familyId = SignedDataOf(person.Get(), kFamilyData);
    if (auto *const family = As<cITSFamily>(TSGlobals()->GetFamilyManager()->GetFamily(familyId)))
        family->InsertObjectIntoGroup1(mNextAgeOutfit.Get());

    const BinCatalogRef catalog;
    mNextAgeOutfit->SetKeepSkins(true);
    catalog->QueuePending(character->GetDataId(), mNextAgeOutfit.Get(), 1);
    mNextAgePicturePending = true;
}

void cPerson::ReloadWalkStyles()
{
    cRZAutoRefCount<cIChoreoQueue> queue;
    if (!Node()->FindExtension(cIChoreoQueue::kIid, queue.AsPPVoid(), nullptr)) return;
    cRZAutoRefCount<cIChoreoHandlerLoco> walking;
    if (!queue->FindHandler(cIChoreoHandlerLoco::kIid, walking.AsPPVoid(), 0)) return;
    while (walking->EntryCount() != 0) walking->RemoveEntryAt(0);
    walking->SetLocoSet(nullptr);
    LoadWalkStyles(0);
}

// 0x28fd40
bool cPerson::ChangeAge(uint32_t code)
{
    constexpr uint32_t kEverything = 0xffff;

    const PersonRef person = PersonOf(Node());
    if (!person) return false;
    ifaces::TokenObjectInfo *const character = CharacterOf(person.Get());
    if (!character || !character->GetFileRef()) return false;
    const cGZPersistResourceKey key = StoredKeyOf(character);
    const OutfitRef stored = LoadOutfit(key);
    if (!stored) return false;
    Age age;
    if (!AgeOfStage(code, age)) return true;

    HeldObjects held(Node()->GetOwner());
    cIPerson *const self = this;
    if (!mNextAgeOutfit || mNextAgeOutfit->GetAges() != age.outfitAge) self->PrepareForAge(age.code);
    // To the simulator a young adult is an adult with a mark.
    const bool youngAdult = age.code == kYoungAdultCode;
    SetDataOf(person.Get(), kYoungAdultData, youngAdult);

    stored->SetValidParts(0);
    stored->MergeFrom(mNextAgeOutfit.Get());
    stored->SetValidParts(kEverything);
    mNextAgeOutfit = nullptr;
    SetSpecialOutfit(person.Get(), 0);
    SetDataOf(person.Get(), kAgeData, static_cast<uint32_t>(youngAdult ? kAdultCode : age.code));
    mOutfit = nullptr;

    Node()->LoadModel(nullptr, 1); // the body of the new age, by SetupShadowAndLayers
    if (!HasFaceSkins(&key, age.outfitAge)) RegenerateOutfit();
    self->SaveOutfit();
    ReloadWalkStyles();
    held.PutBack();

    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(kAgeChangedMessage);
    message->SetData1(character->GetDataId());
    message->SetData2(static_cast<uint32_t>(SignedDataOf(person.Get(), kFamilyData)));
    Send(message.Get());
    person->ApplyPetScale();
    return true;
}

// 0x28fd10
int32_t cPerson::RunChangeAge(void * /*elem*/, const uint8_t *operands)
{
    ChangeAge(operands[4]);
    return 1;
}

void cPerson::TakeNextAgePicture()
{
    const BinCatalogRef catalog;
    ifaces::TokenObjectInfo *const character = Node()->GetOwner()->GetObjectInfo();
    OutfitRef grown;
    if (!catalog->TakeFinished(character->GetDataId(), grown.AsPPVoid(), false)) return;

    // The picture is taken as of the character's age, which is the new one only for as long as that lasts.
    const OutfitRef stored = StoredOutfitOf(character);
    const uint32_t ages = stored->GetAges();
    stored->SetAges(grown->GetAges());
    cRZAutoRefCount<cIGZUnknown> properties;
    grown->QueryInterface(cGZPersistResourceKeyFilter::kIidUnknown, properties.AsPPVoid());
    Thumbnails().Take(character->GetDataId(), properties.Get());
    stored->SetAges(ages);
    mNextAgePicturePending = false;
}

// ---- the body ----
void cPerson::TakePreparedModel(Outfit *prepared, Outfit *stored)
{
    constexpr uint32_t kDressedWords[] = {kSkinWordAccessory, kSkinWordBody,      kSkinWordTop,
                                          kSkinWordBottom,    kSkinWordFace,      kSkinWordHairExtra,
                                          kSkinWordHair,      kSkinWordTail,      kSkinWordEars};

    if (stored->GetAges() != prepared->GetAges() || stored->GetSpecies() != prepared->GetSpecies()) return;
    mSkeletonModel = As<cICompositionTreeNode>(prepared->GetKeptSkinsModel());
    if (!mSkeletonModel) return;
    for (const uint32_t word : kDressedWords) prepared->UndoSkins(mSkeletonModel.Get(), word);
    if (stored != prepared) stored->CopyKeptSkinsFrom(prepared);
}

// 0x28d9a0
void cPerson::SetupShadowAndLayers(uint8_t wasUnloaded)
{
    const BinCatalogRef catalog;
    ifaces::TokenObjectInfo *const character = Node()->GetOwner()->GetObjectInfo();

    nGZSceneGraph::UndoAllSkins(Node());
    while (Node()->HasChildren()) Node()->RemoveChild(Node()->GetChildren().mCurrent);
    mOutfit = nullptr;
    mSkeletonModel = nullptr;
    mShapeRef = nullptr;

    OutfitRef prepared;
    catalog->TakePending(character->GetDataId(), prepared.AsPPVoid(), true);
    const OutfitRef stored = StoredOutfitOf(character);
    if (!stored) return;
    if (prepared) TakePreparedModel(prepared.Get(), stored.Get());
    if (!mSkeletonModel) {
        stored->LoadSkeletonModel(mSkeletonModel.AsOut());
        if (!mSkeletonModel) return;
    }

    const float stretch = stored->GetStretch();
    static_cast<cISceneManager *>(GetCachedSceneManager())->AddChildNode(Node(), mSkeletonModel.Get());
    SetUpSkeleton(wasUnloaded, stretch);
    ReapplyOutfit();

    const auto settings = SystemService<ifaces::cIGZPropertySetString>(0x0ac1887e, 0x4bb0d269);
    gz::AnyBoolean simShadows(0);
    GZServiceString name("simShadows");
    if (settings->GetPropertyValue(&name, &simShadows)) mSimShadows = simShadows.mValue != 0;

    AddCensorBoxes();
    if (mNextAgePicturePending) {
        Thumbnails().Take(character->GetDataId(), nullptr);
        mNextAgePicturePending = false;
    }
    cObject::SetupShadowAndLayers(wasUnloaded);
}

} // namespace nTSSG
