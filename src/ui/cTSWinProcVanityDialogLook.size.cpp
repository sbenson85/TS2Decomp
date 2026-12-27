// cTSWinProcVanityDialog (src/ui/cTSWinProcVanityDialog.h): what the sim looks like. The head view, the overlays and
// jewelry the dialog can offer, and the edited look put on the sim or dropped. Built /O1 as the game's.
#include "ui/cTSWinProcVanityDialogHelpers.h"

#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cGZPersistResourceKeyFilterByType.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "misc/UtilitiesD.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/TopCallersA.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimDNA.h" // SkinKeyToText
#include "ui/cTSUICASComponent.h"
#include "ui/cTSWinPersonHead.h"
#include "ui/cTSWinSceneDBShape.h"

#include <utility>

using namespace nTSCASCore;
using namespace vanity;
using WindowRef = cRZAutoRefCount<ifaces::cIGZWin>;

namespace {

constexpr uint32_t kCategoryCount = 13; // an outfit's category bits

constexpr uint32_t kSkinTypeId = 0xebcf3e27; // cTSSkinEntry

// The jewelry panel's two layouts and its lists.
constexpr uint32_t kJewelryPairWindow = 0x10006600;
constexpr uint32_t kJewelryListWindow = 0x10006601;
constexpr uint32_t kJewelryList = 0x6ca52070;
constexpr uint32_t kJewelryLeftList = 0x6ca52071;
constexpr uint32_t kJewelryRightList = 0x6ca52072;

constexpr uint32_t kPersonDataOutfitKind = 0x08;
constexpr uint32_t kPersonDataFamily = 0x3d;
constexpr uint32_t kPersonDataOutfitSourceLow = 0x77;
constexpr uint32_t kPersonDataOutfitSourceHigh = 0x78;

constexpr uint32_t kFaceSkinWord = 9; // what the head's skins are attached and undone under

constexpr uint32_t kPersonModelClass = 0xfa1c39f7;
constexpr uint32_t kPersonModelIid = 0x1a34f3f4;

// The person's model component (class 0xfa1c39f7, iid 0x1a34f3f4), as src/ts/cTSLoadLotController.cpp has it: cIGZUnknown
// is a virtual base, the class's own slots start at 0.
class cIPersonModelComponent : public virtual cIGZUnknown {
public:
    // Slots 0..4, 6 and 7 are not called here.
    virtual void UnidentifiedModel0() = 0;
    virtual void UnidentifiedModel1() = 0;
    virtual void UnidentifiedModel2() = 0;
    virtual void UnidentifiedModel3() = 0;
    virtual void UnidentifiedModel4() = 0;
    virtual void PrepareOutfitChange() = 0; // slot 5 (our name: called right before slot 8)
    virtual void UnidentifiedModel6() = 0;
    virtual void UnidentifiedModel7() = 0;
    virtual void ApplyAgeAndOutfit(int32_t age, uint32_t flag1, uint32_t outfitPacked, uint32_t arg3,
                                   uint32_t flag2) = 0; // slot 8
};

const char *SkeletonName(uint32_t ages)
{
    switch (ages) {
    case 1: return "puskel"; // toddlers
    case 2: return "cuskel"; // children
    default: return "auskel";
    }
}

template <class Overlay>
bool Offers(cIGZUnknown *entry, const cTSWinProcVanityDialog::IdSet &subtypes, const cTSWinProcVanityDialog::IdSet &bins)
{
    cRZAutoRefCount<Overlay> overlay;
    entry->QueryInterface(Overlay::kInterfaceId, overlay.AsPPVoid());
    if (!overlay || subtypes.count(overlay->GetSubtype()) == 0) return false;
    return bins.empty() || bins.count(overlay->GetBin()) != 0;
}

} // namespace

// ---- Taking or dropping the look ------------------------------------------------------------------------------------

bool cTSWinProcVanityDialog::AcceptChanges()
{
    if (!mWindow) return false;
    if (mOutfit) ApplyLook();
    ServiceCallWithHeld(mWindow.Get(), 1);
    mState = kCommandA;
    return true;
}

void cTSWinProcVanityDialog::ApplyLook()
{
    cITSCASBodyPartSystem *bodyParts = BodyPartSystem();
    cITSCASSystem *cas = CASSystem();
    if (mHairAllowed) {
        mOutfit->SetHairTone(*mEditor->GetHairTone());
        for (uint32_t i = 0; i < kCategoryCount; ++i) {
            if (((1u << i) & (kCategorySkinTone | kCategoryNakedOverlay)) != 0) continue;
            const SkinKey hair = *AsSkinKey(mEditor->GetHairKey(i));
            if (!SameKey(hair, SkinKey{})) cas->ApplyParts(mOutfit.Get(), &hair, i);
        }
    }
    if (cITSSimOutfitData *edited = mEditor->GetOutfit()) {
        for (uint32_t i = 0; i < kCategoryCount; ++i) {
            const uint32_t category = 1u << i;
            if ((category & (kCategorySkinTone | kCategoryTryOn | kCategoryNakedOverlay)) != 0) continue;
            const ResourceKeyVector *accessories = edited->FindPartKeys(kPartAccessory, category);
            mOutfit->ClearPartKeys(kPartAccessory, category);
            if (accessories != nullptr) AddPartKeys(mOutfit.Get(), kPartAccessory, category, accessories);
        }
    }

    const int32_t simId = mPerson->GetSimObject()->GetObjectInfo()->GetGUID();
    bodyParts->SaveSnapshot(simId);
    const SkinKey skinTone = *AsSkinKey(mEditor->GetSkinTone());
    const uint32_t laterAges = HasSkinsForLaterAges() ? 2 : 0;
    cas->RunOutfitJob(simId, 1 | laterAges | (mCompact ? 0x10 : 8), &mFacialHairColor, &skinTone, 0);
    {
        cRZAutoRefCount<cIPersonModelComponent> model;
        mPerson->GetSimObject()->QueryComponent(kPersonModelClass, kPersonModelIid, model.AsPPVoid());
        if (model) {
            mOutfit->SetWearOverrides(mOutfitFlag);
            const auto kind = static_cast<int16_t>(mPerson->GetPersonData(kPersonDataOutfitKind, 1));
            const auto low = static_cast<uint16_t>(mPerson->GetPersonData(kPersonDataOutfitSourceLow, 1));
            const auto high = static_cast<uint16_t>(mPerson->GetPersonData(kPersonDataOutfitSourceHigh, 1));
            model->PrepareOutfitChange();
            model->ApplyAgeAndOutfit(kind, 1, low | static_cast<uint32_t>(high) << 16, 0, 1);
        }
        bodyParts->ClearData(kAllFaceData);
    }
}

bool cTSWinProcVanityDialog::CancelChanges()
{
    if (!mWindow) return false;
    if (mOutfit) {
        mOutfit->SetHairTone(mOriginalHairTone);
        mOutfit->SetWearOverrides(mOutfitFlag);
        BodyPartSystem()->ClearData(kAllFaceData);
    }
    ServiceCallWithHeld(mWindow.Get(), 0);
    mState = kCommandB;
    return true;
}

bool cTSWinProcVanityDialog::HasSkinsForLaterAges()
{
    if (!mOutfit) return false;
    cITSPersistSystem *persist = PersistSystem();
    cRZAutoRefCount<cIGZPersistDBSegment> segment;
    const cGZPersistResourceKey outfitKey = mOutfit->GetKey();
    persist->FindSegment(&outfitKey.type, cIGZPersistDBSegment::kIID, segment.AsPPVoid());
    if (!segment) return false;

    constexpr uint32_t kAgesButBaby = 0x5f;
    const uint32_t age = mOutfit->GetAges();
    uint32_t missing = age | (~(2 * age - 1) & kAgesButBaby); // the age's bit and those above it
    cIGZPersistResourceKeyList skins;
    cGZPersistResourceKeyFilterByType skinFilter(kSkinTypeId);
    segment->GetResourceKeyList(&skins, &skinFilter);
    for (const cGZPersistResourceKey &key : skins) {
        cRZAutoRefCount<cITSSkinEntryBase> skin;
        persist->GetResource(&key.type, cITSSkinEntryBase::kInterfaceId, skin.AsPPVoid(), 0, 0);
        missing &= ~skin->GetAge();
    }
    return missing == 0;
}

// ---- The head view --------------------------------------------------------------------------------------------------

bool cTSWinProcVanityDialog::RefreshHead()
{
    const uint32_t category = mEditor->GetCategory();
    for (const uint32_t part : kOutfitParts) {
        mOutfit->ClearPartKeys(part, kCategoryTryOn);
        if (part == kPartFace) continue;
        AddPartKeys(mOutfit.Get(), part, kCategoryTryOn, mOutfit->FindPartKeys(part, 1u << mEditor->GetCategory()));
    }
    if (!mHead || !mPerson || !mEditor) return false;
    cRZAutoRefCount<cITSWinSceneDBShape> shape;
    if (!mHead->QueryInterface(cITSWinSceneDBShape::kIid, shape.AsPPVoid())) return false;

    // The hair of the active category, or the one that stands in for it on this sim.
    cGZPersistResourceKey hair = *mEditor->GetHairKey(mEditor->GetCategory());
    FetchSkinCatalog();
    const uint32_t categoryBit = 1u << mEditor->GetCategory();
    cRZAutoRefCount<cITSSkinEntry> hairEntry;
    if (CASSystem()->LoadResource(AsSkinKey(&hair), cITSSkinEntry::kInterfaceId, hairEntry.AsPPVoid())) {
        auto *fitting = static_cast<cITSSkinEntry *>(CASSystem()->FindSkinPart(
            categoryBit, hairEntry.Get(), mOutfit->GetAges(), mOutfit->GetGenders(), AsSkinKey(mEditor->GetSkinTone()),
            AsSkinKey(mEditor->GetHairTone()), 1));
        if (fitting != nullptr) hair = fitting->GetSkinEntryBase()->GetKey();
    }
    mOutfit->SetPartKey(kPartHair, kCategoryTryOn, hair);
    mOutfit->SetKeptSkinsModel(nullptr);
    mOutfit->SetWearOverrides(false);
    ShowPerson();

    const char *skeleton = SkeletonName(mOutfit->GetAges());
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> root;
    if (!shape->QueryShapeInterface(nGZSceneGraph::cIShapeRefNode::kIid, root.AsPPVoid())) return false;
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> skeletonNode;
    nGZSceneGraph::FindNodeOfKindByName(skeleton, root.Get(), 0xf, nGZSceneGraph::cICompositionTreeNode::kIid,
                                        skeletonNode.AsPPVoid());
    if (skeletonNode) AttachFace(skeletonNode.Get(), category);
    return true;
}

// The person given to the head view in the try-on category, with no other outfit's source on them while it reads them.
void cTSWinProcVanityDialog::ShowPerson()
{
    const auto low = static_cast<uint16_t>(mPerson->GetPersonData(kPersonDataOutfitSourceLow, 1));
    const auto high = static_cast<uint16_t>(mPerson->GetPersonData(kPersonDataOutfitSourceHigh, 1));
    mPerson->SetPersonData(kPersonDataOutfitSourceLow, 0, 1);
    mPerson->SetPersonData(kPersonDataOutfitSourceHigh, 0, 1);
    mHead->SetPersonHead(mPerson.Get(), kCategoryTryOn, 0);
    mPerson->SetPersonData(kPersonDataOutfitSourceLow, low, 1);
    mPerson->SetPersonData(kPersonDataOutfitSourceHigh, high, 1);
}

// The edited face, with the accessories worn in `category` and what is linked to it, in place of the skeleton's own.
void cTSWinProcVanityDialog::AttachFace(nGZSceneGraph::cICompositionTreeNode *skeleton, uint32_t category)
{
    cITSCASBodyPartSystem *bodyParts = BodyPartSystem();
    bodyParts->ClearPartWeight(8, -1);
    if (const ResourceKeyVector *accessories = mEditor->GetOutfit()->FindPartKeys(kPartAccessory, 1u << category)) {
        for (const cGZPersistResourceKey &key : *accessories) {
            cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
            const uint32_t loaded = PersistSystem()->GetResource(&key.type, cITSMeshOverlayEntry::kInterfaceId,
                                                                 mesh.AsPPVoid(), 0, 0);
            if (!static_cast<uint8_t>(loaded)) continue;
            GZServiceString family;
            SkinKeyToText(mesh->GetFamily(), &family);
            bodyParts->ApplyGuidText(family.c_str(), 1, 0);
        }
    }
    bodyParts->ApplyAll(mEditor->GetAgeCode(), mEditor->GetGenderCode(), 1, 0, 0, 0);

    const cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> model(skeleton->GetParent());
    nGZSceneGraph::UndoSkinsWithWord(model.Get(), kFaceSkinWord);
    const cRZAutoRefCount<nGZSceneGraph::cIObjectGraphNode> face(static_cast<nGZSceneGraph::cIObjectGraphNode *>(
        bodyParts->GetPart(mEditor->GetAgeCode(), mEditor->GetGenderCode(), 0)));
    cRZAutoRefCount<nGZSceneGraph::cIShape> faceCopy;
    face->Clone(1, nGZSceneGraph::cIShape::kIid, faceCopy.AsPPVoid(), nullptr);
    mOutfit->AttachSkin(model.Get(), skeleton, faceCopy.Get(), kFaceSkinWord, "face", false);

    ServiceRefVector linked{};
    bodyParts->CollectLinkedParts(mEditor->GetAgeCode(), mEditor->GetGenderCode(), 0, &linked, nullptr, nullptr);
    for (void **part = linked.mFirst; part != linked.mLast; ++part) {
        mOutfit->AttachSkin(model.Get(), skeleton, static_cast<nGZSceneGraph::cIShape *>(*part), kFaceSkinWord, "face",
                            false);
    }
    linked.ReleaseAndFree();
}

// ---- What there is to offer -----------------------------------------------------------------------------------------

bool cTSWinProcVanityDialog::HasCosmetics(const IdSet *subtypes, const IdSet *bins)
{
    SkinKey hairColor;
    HairColorKey(&hairColor, mOutfit->GetAges(), mOutfit->GetGenders(), AsSkinKey(mEditor->GetHairTone()));
    const SkinKey skinTone = *AsSkinKey(mEditor->GetSkinTone());
    CASItemVector items;
    CASSystem()->GetCosmetics(mCosmeticsBin.Get(), &items, mOutfit->GetAges(), mOutfit->GetGenders(),
                              mOutfit->GetSpecies(), &skinTone, &hairColor, nullptr, 0xffffffff, 0xfffffffe);
    for (const CASItem &item : items) {
        auto *entry = static_cast<cITSSkinEntryBase *>(item.refs[CASItem::kRefOverlay].Get());
        const uint32_t type = entry->GetSkinType();
        if (type == cTSTextureOverlayEntry::kSkinTypeTextureOverlay &&
            Offers<cITSTextureOverlayEntry>(entry, *subtypes, *bins)) {
            return true;
        }
        if (type == cTSMeshOverlayEntry::kSkinTypeMeshOverlay && Offers<cITSMeshOverlayEntry>(entry, *subtypes, *bins)) {
            return true;
        }
    }
    return false;
}

cITSFamily *cTSWinProcVanityDialog::GetSimFamily()
{
    auto *families = reinterpret_cast<cITSFamilyManager *>(TSGlobals()->GetFamilyManager());
    return families->GetFamily(static_cast<int16_t>(mPerson->GetPersonData(kPersonDataFamily, 1)));
}

bool cTSWinProcVanityDialog::HasFamilyJewelry(const IdSet *bins)
{
    if (!mPerson) return false;
    cITSFamily *family = GetSimFamily();
    if (family == nullptr) return false;
    CASItemVector items;
    CASSystem()->GetCosmetics(nullptr, &items, mOutfit->GetAges(), mOutfit->GetGenders(), mOutfit->GetSpecies(), nullptr,
                              nullptr, nullptr, 0xffffffff, 0xfffffffe);
    for (const CASItem &item : items) {
        auto *entry = static_cast<cITSSkinEntryBase *>(item.refs[CASItem::kRefOverlay].Get());
        const cGZPersistResourceKey key = entry->GetKey();
        if (!family->HasObjectInGroup1(reinterpret_cast<const FamilyKey *>(&key))) continue;
        cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
        PersistSystem()->GetResource(&key.type, cITSMeshOverlayEntry::kInterfaceId, mesh.AsPPVoid(), 0, 0);
        if (mesh && bins->count(mesh->GetBin()) != 0) return true;
    }
    return false;
}

// ---- Jewelry --------------------------------------------------------------------------------------------------------

uint32_t __stdcall cTSWinProcVanityDialog::CategoryOfButton(uint32_t button)
{
    switch (button) {
    case kButtonFormal: return 5;
    case kButtonUnderwear: return 6;
    case kButtonSleepwear: return 4;
    case kButtonSwimwear: return 3;
    case kButtonAthletic: return 9;
    case kButtonOuterwear: return 12;
    default: return 0; // everyday
    }
}

uint32_t __stdcall cTSWinProcVanityDialog::ButtonOfCategory(uint32_t category)
{
    switch (category) {
    case 3: return kButtonSwimwear;
    case 4: return kButtonSleepwear;
    case 5: return kButtonFormal;
    case 6: return kButtonUnderwear;
    case 9: return kButtonAthletic;
    case 12: return kButtonOuterwear;
    default: return kButtonEveryday;
    }
}

void cTSWinProcVanityDialog::SelectCategory(uint32_t button)
{
    if (button == kButtonAllCategories || button == kButtonOneCategory) {
        ToggleAllCategories(button);
        return;
    }
    mPreviousCategory = mCategory;
    mCategory = CategoryOfButton(button);
    mEditor->SetCategory(mCategory);
    WindowRef panel;
    if (FindPanel(mWindow.Get(), kJewelryPanel, panel)) {
        for (const uint32_t other : kCategoryButtons) FindChildAndSetEnabled(panel.Get(), other, button == other);
    }
    for (uint32_t i = 0; i < kJewelryButtonCount; ++i) ShowJewelry(kFirstJewelryButton | i);
    RefreshHead();
    ShowJewelry(mJewelryTab);
}

// Which of the two buttons was pressed does not matter.
void cTSWinProcVanityDialog::ToggleAllCategories(uint32_t)
{
    mAllCategories = !mAllCategories;
    mEditor->SetAllCategories(mAllCategories);
    UpdateCategoryButtons();
    if (mAllCategories) SelectCategory(kButtonEveryday);
}

// A category's button is enabled when each category is set on its own and the sim has clothes for it.
void cTSWinProcVanityDialog::UpdateCategoryButtons()
{
    WindowRef panel;
    if (!FindPanel(mWindow.Get(), kJewelryPanel, panel)) return;
    SetChildFlagNotify(panel.Get(), kButtonAllCategories, mAllCategories, 0);
    SetChildFlagNotify(panel.Get(), kButtonOneCategory, !mAllCategories, 0);
    for (const uint32_t button : kCategoryButtons) {
        FindChildAndSetEnabled(panel.Get(), button, mCategory == CategoryOfButton(button));
    }

    const uint32_t ages = mOutfit->GetAges();
    const uint32_t genders = mOutfit->GetGenders();
    const SkinKey skinTone = *AsSkinKey(mOutfit->GetSkinTone());
    const SkinKey hairTone = *AsSkinKey(mOutfit->GetHairTone());
    const uint32_t species = mOutfit->GetSpecies();
    for (const uint32_t button : kCategoryButtons) {
        const uint32_t parts = button == kButtonEveryday ? kPartTop | kPartBody | kPartBottom : kPartBody;
        const bool hasClothes = CASSystem()->HasFragments(ages, genders, parts, 1u << CategoryOfButton(button), &skinTone,
                                                          &hairTone, species);
        SetWindowEnabled(panel.Get(), button, !mAllCategories && hasClothes);
    }
    ShowJewelry(mJewelryTab);
}

void cTSWinProcVanityDialog::ShowJewelry(uint32_t button)
{
    const IdList subtypes{8}; // the mesh overlays' subtype for jewelry
    switch (button) {
    case kFirstJewelryButton: ShowJewelryPair(subtypes, {0x32}, {0x33}); break;
    case kFirstJewelryButton + 1: ShowJewelryList(subtypes, {0x34}); break;
    case kFirstJewelryButton + 2: ShowJewelryPair(subtypes, {0x35}, {0x36}); break;
    case kFirstJewelryButton + 3: ShowJewelryPair(subtypes, {0x3a, 0x3d, 0x3f}, {0x3b, 0x3c, 0x3e, 0x40}); break;
    case kFirstJewelryButton + 4: ShowJewelryList(subtypes, {0x37, 0x38, 0x39}); break;
    default: break;
    }
}

void cTSWinProcVanityDialog::OfferJewelry(cITSUICASComponentOverlays *list, const IdList &subtypes, const IdList &bins)
{
    list->SetSubtypes(&subtypes);
    list->SetLayers(&bins);
    list->SetCategory(mCategory);
    mEditor->SetAllCategories(mAllCategories);
    list->SetHousehold(GetSimFamily());
    list->GetComponent()->Open();
}

void cTSWinProcVanityDialog::ShowJewelryList(IdList subtypes, IdList bins)
{
    WindowRef panel;
    if (FindPanel(mWindow.Get(), kJewelryPairWindow, panel)) panel->Hide();
    if (FindPanel(mWindow.Get(), kJewelryListWindow, panel)) panel->SetVisible(1);
    cRZAutoRefCount<cITSUICASComponentOverlays> list;
    if (panel->GetChildInterfaceRecursive(kJewelryList, cITSUICASComponentOverlays::kIid, list.AsPPVoid())) {
        OfferJewelry(list.Get(), subtypes, bins);
        list->GetComponent()->GetWindow()->SetVisible(1);
    }
}

void cTSWinProcVanityDialog::ShowJewelryPair(IdList subtypes, IdList leftBins, IdList rightBins)
{
    WindowRef panel;
    if (FindPanel(mWindow.Get(), kJewelryListWindow, panel)) panel->Hide();
    if (FindPanel(mWindow.Get(), kJewelryPairWindow, panel)) panel->SetVisible(1);
    cRZAutoRefCount<cITSUICASComponentOverlays> list;
    if (panel->GetChildInterfaceRecursive(kJewelryLeftList, cITSUICASComponentOverlays::kIid, list.AsPPVoid())) {
        OfferJewelry(list.Get(), subtypes, leftBins); // the left list's window is not shown here, as in the original
    }
    if (panel->GetChildInterfaceRecursive(kJewelryRightList, cITSUICASComponentOverlays::kIid, list.AsPPVoid())) {
        OfferJewelry(list.Get(), subtypes, rightBins);
        list->GetComponent()->GetWindow()->SetVisible(1);
    }
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcVanityDialogAdapters;

bool __fastcall Adapters::AcceptChanges(Self *self) { return self->Self::AcceptChanges(); }
bool __fastcall Adapters::CancelChanges(Self *self) { return self->Self::CancelChanges(); }
bool __fastcall Adapters::RefreshHead(Self *self) { return self->Self::RefreshHead(); }
bool __fastcall Adapters::HasCosmetics(Self *self, void *, const IdSet *subtypes, const IdSet *bins)
{
    return self->Self::HasCosmetics(subtypes, bins);
}
bool __fastcall Adapters::HasFamilyJewelry(Self *self, void *, const IdSet *bins)
{
    return self->Self::HasFamilyJewelry(bins);
}
void __fastcall Adapters::SelectCategory(Self *self, void *, uint32_t button) { self->SelectCategory(button); }
void __fastcall Adapters::ToggleAllCategories(Self *self, void *, uint32_t button) { self->ToggleAllCategories(button); }
void __fastcall Adapters::UpdateCategoryButtons(Self *self) { self->UpdateCategoryButtons(); }
void __fastcall Adapters::ShowJewelry(Self *self, void *, uint32_t button) { self->ShowJewelry(button); }
void __fastcall Adapters::ShowJewelryList(Self *self, void *, IdList subtypes, IdList bins)
{
    self->ShowJewelryList(std::move(subtypes), std::move(bins));
}
void __fastcall Adapters::ShowJewelryPair(Self *self, void *, IdList subtypes, IdList leftBins, IdList rightBins)
{
    self->ShowJewelryPair(std::move(subtypes), std::move(leftBins), std::move(rightBins));
}
bool __fastcall Adapters::HasSkinsForLaterAges(Self *self) { return self->HasSkinsForLaterAges(); }
