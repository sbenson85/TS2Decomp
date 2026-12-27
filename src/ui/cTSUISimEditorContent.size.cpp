// cTSUISimEditor (ui/cTSUISimEditor.h): a player's content is deleted while Sims of the family wear it. The Sims, and each
// of their undo steps, get what the game puts in its place. Built /O1 as the game's.
#include "ui/cTSUISimEditor.h"

#include "cas/OutfitHelpers.h"
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinToneEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "ui/CASPanelParts.h" // KeyText
#include "ui/cTSUISimEditorParts.h"
#include "ui/cTSWinProcVanityDialogHelpers.h"

#include <set>
#include <vector>

using namespace nTSCASCore;
using namespace sim_editor;

namespace {

// Types of resources.
constexpr uint32_t kMeshOverlay = 0x0c1fe246, kTextureOverlay = 0x2c1fd8a1, kSkinTone = 0x4c158081, kSkin = 0xebcf3e27;
constexpr uint32_t kPersistResource = 0x456b8f1d; // cIGZPersistResource
constexpr uint32_t kEyeColorSubtype = 3; // of an overlay
constexpr const char *kEyeColorInstead = "e43f3360-3a08-4755-8b83-a0d37a6c424b";
constexpr uint32_t kAnySpecies = ~0u;

bool ContainsKey(const ResourceKeyVector *keys, const cGZPersistResourceKey &key)
{
    if (!keys) return false;
    for (const cGZPersistResourceKey &other : *keys)
        if (IsSameId(other, key)) return true;
    return false;
}

// The resource as the entry T, or null.
template <class T> cRZAutoRefCount<T> Entry(cIGZPersistResource *resource)
{
    cRZAutoRefCount<T> entry;
    resource->QueryInterface(T::kInterfaceId, entry.AsPPVoid());
    return entry;
}

} // namespace

// What was deleted, and what comes in its place.
struct cTSUISimEditor::DeletedContent {
    int32_t mChanges = 0; // SimEditorChange bits: what it is of a Sim's look; 0 for nothing a Sim has
    Key mKey{};           // a skin's resource, or the family of a tone or an overlay
    Key mInstead{};       // the tone, eye colour or skin

    // Of hair, whose tone is mKey and mInstead: the skin.
    Key mHairInstead{};
    // Of hair and clothes. No categories: every one.
    uint32_t mParts = 0, mCategories = 0;
    uint32_t mAges = 0, mGenders = 0;
};

cTSUISimEditor::DeletedContent cTSUISimEditor::DeletedOverlay(uint32_t subtype, const Key &family)
{
    DeletedContent deleted;
    deleted.mChanges = kChangedLook;
    deleted.mKey = family;
    if (subtype == kEyeColorSubtype) {
        deleted.mChanges |= kChangedEyeColor;
        deleted.mInstead = nTSGenetics::ParseKey(kEyeColorInstead);
    }
    return deleted;
}

cTSUISimEditor::DeletedContent cTSUISimEditor::DeletedSkin(const Key &key, cITSSkinEntry *skin)
{
    cITSSkinEntryBase *const entry = skin->GetSkinEntryBase();
    DeletedContent deleted;
    deleted.mParts = entry->GetParts();
    deleted.mCategories = skin->GetCategory();
    deleted.mAges = entry->GetAge();
    deleted.mGenders = entry->GetGender();
    if (deleted.mParts & kPartHair) {
        // All hair of its tone goes: the Sim gets black hair of the same style, if there is any.
        deleted.mChanges = kChangedHairTone | kChangedClothes;
        deleted.mKey = *skin->GetHairTone();
        deleted.mInstead = kBlackHairTone;
        auto *const black = static_cast<cITSSkinEntry *>(mCAS->FindSkinPart(
            deleted.mCategories, skin, deleted.mAges, deleted.mGenders, nullptr, AsSkinKey(&deleted.mInstead), 0));
        if (black) deleted.mHairInstead = black->GetSkinEntryBase()->GetKey();
    } else {
        deleted.mChanges = kChangedCategory;
        deleted.mKey = key;
        CASItemVector items;
        mCAS->QueryFragments(nullptr, &items, deleted.mAges, deleted.mGenders, nullptr, nullptr, kAnySpecies, deleted.mParts,
                             deleted.mCategories, kUseByDefault, 0);
        if (!items.empty()) {
            auto *const first = static_cast<cITSSkinEntry *>(items.front().refs[CASItem::kRefBinSkin].Get());
            deleted.mInstead = first->GetSkinEntryBase()->GetKey();
        }
    }
    return deleted;
}

cTSUISimEditor::DeletedContent cTSUISimEditor::Describe(const Key &key, cIGZPersistResource *resource)
{
    switch (key.type) {
    case kMeshOverlay:
        if (const auto overlay = Entry<cITSMeshOverlayEntry>(resource)) return DeletedOverlay(overlay->GetSubtype(), *overlay->GetFamily());
        break;
    case kTextureOverlay:
        if (const auto overlay = Entry<cITSTextureOverlayEntry>(resource)) return DeletedOverlay(overlay->GetSubtype(), *overlay->GetFamily());
        break;
    case kSkinTone:
        if (const auto tone = Entry<cITSSkinToneEntry>(resource)) {
            DeletedContent deleted;
            deleted.mChanges = kChangedSkinTone;
            deleted.mKey = *tone->GetFamily();
            deleted.mInstead = kDefaultSkinTone;
            return deleted;
        }
        break;
    case kSkin:
        if (const auto skin = Entry<cITSSkinEntry>(resource)) return DeletedSkin(key, skin.Get());
        break;
    default: break;
    }
    return {};
}

void cTSUISimEditor::OnContentDeleted(const Key *key)
{
    cRZAutoRefCount<cIGZPersistResource> resource;
    if (!GetResource(As<ifaces::cITSPersistSystem>(vanity::PersistSystem()), key, kPersistResource, resource)) return;
    const DeletedContent deleted = Describe(*key, resource.Get());
    if (deleted.mChanges == 0) return;

    std::set<int32_t> changed;
    const auto takeFrom = [&](SimEditorData &step) {
        if (TakeFrom(deleted, step)) changed.insert(step.mSimId);
    };
    for (auto &[id, sim] : mSims) takeFrom(sim);
    for (auto &[id, history] : mHistories) {
        for (SimEditorData &step : history.mUndo) takeFrom(step);
        for (SimEditorData &step : history.mRedo) takeFrom(step);
    }
    if (changed.empty()) return;

    // The edited Sim is stored and shown when it is done.
    changed.erase(GetEditedSim()->mSimId);
    for (const int32_t id : changed) {
        SimEditorData &sim = mSims[id];
        sim.StoreOutfit(false, 1);
        static_cast<nTSSG::cIObject *>(BodyOf(sim))->LoadModel(nullptr, true);
    }
}

// Whether the Sim had it, at that step.
bool cTSUISimEditor::TakeFrom(const DeletedContent &deleted, SimEditorData &step)
{
    bool changed = false;
    if ((deleted.mChanges & kChangedSkinTone) && IsSameId(*step.mOutfit->GetSkinTone(), deleted.mKey)) {
        changed = true;
        SetSkinToneGenes(step, deleted.mInstead);
        step.mOutfit->SetSkinTone(deleted.mInstead);
        step.mOutfit->SelectSkinToneParts();
    }

    if (deleted.mChanges & kChangedEyeColor) {
        if (IsSameId(*step.mOutfit->GetEyeColor(), deleted.mKey)) {
            changed = true;
            SetGene(step, nTSGenetics::kEyeColorGene, deleted.mInstead);
            step.mOutfit->SetEyeColor(deleted.mInstead);
            ChangeFaceOf(step, [&] {
                mBody->ApplyGuidText(nTSUICAS::KeyText(deleted.mInstead).ToChar(), true, false);
                return true;
            });
        }
    } else if (deleted.mChanges & kChangedLook) {
        if (mCAS->FindFaceOverlay(step.mOutfit.Get(), 2)) changed = true;
        const bool worn = ChangeFaceOf(step, [&] {
            const cRZString overlay = nTSUICAS::KeyText(deleted.mKey);
            if (!mBody->IsGuidApplied(step.mAge, step.mGender, overlay.ToChar())) return false;
            mBody->ApplyGuidText(overlay.ToChar(), false, false);
            return true;
        });
        if (worn) changed = true;
    }

    if ((deleted.mChanges & kChangedHairTone) && IsSameId(*step.mOutfit->GetHairTone(), deleted.mKey)) {
        changed = true;
        SetGene(step, nTSGenetics::kHairToneGene, deleted.mInstead);
        for (Outfit *const outfit : OutfitsFor(deleted, step)) {
            outfit->SetHairTone(deleted.mInstead);
            mCAS->ApplyParts(outfit, AsSkinKey(&deleted.mHairInstead), kEveryCategoryIndex);
        }
        const ResourceKeyVector *const hair =
            step.OutfitFor(step.mAge, step.mGender, true)->FindPartKeys(deleted.mParts, kCategoryCasual1);
        if (hair && !hair->empty()) {
            const Key everyday = hair->front();
            step.SetHairKey(0, &everyday, SimEditorData::kHairOfOwnGender);
        }
    }

    if (deleted.mChanges & kChangedCategory) {
        for (Outfit *const outfit : OutfitsFor(deleted, step)) {
            for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
                const uint32_t category = 1 << i;
                if (deleted.mCategories != 0 && !(deleted.mCategories & category)) continue;
                if (!ContainsKey(outfit->FindPartKeys(deleted.mParts, category), deleted.mKey)) continue;
                changed = true;
                outfit->RemovePartKey(deleted.mParts, category, deleted.mKey);
                outfit->AddPartKey(deleted.mParts, category, deleted.mInstead);
            }
        }
    }
    return changed;
}

// The outfits of a step that the skin is for: the one that is edited, and those for the other ages and genders.
std::vector<cTSUISimEditor::Outfit *> cTSUISimEditor::OutfitsFor(const DeletedContent &skin, SimEditorData &step)
{
    std::vector<Outfit *> outfits;
    const auto addFitting = [&](Outfit *outfit) {
        if (outfit && outfit->GetAges() == skin.mAges && outfit->GetGenders() == skin.mGenders) outfits.push_back(outfit);
    };
    addFitting(step.mOutfit.Get());
    for (uint32_t i = 0; i < GetAgeCount(); ++i)
        for (uint32_t j = 0; j < GetGenderCount(); ++j) addFitting(step.OutfitFor(GetAgeAt(i), GetGenderAt(j), false));
    return outfits;
}

// Works on the face as it was at a step, in the body part system, which goes back to the edited Sim's then. `change`: whether
// the step keeps what was done.
template <class Change> bool cTSUISimEditor::ChangeFaceOf(const SimEditorData &step, Change change)
{
    mBody->SaveSnapshot(GetEditedSim()->mSimId);
    mBody->RestoreSnapshot(step.mPersonDataId);
    mBody->RebuildPartMaterials(step.mAge, step.mGender, 0, false);
    const bool changed = change();
    if (changed) mBody->SaveSnapshot(step.mPersonDataId);
    mBody->RestoreSnapshot(GetEditedSim()->mSimId);
    return changed;
}
