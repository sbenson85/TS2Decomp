// What the clothing dialogs share (src/ui/ClothingDialogShared.h). Built /O1 as the game's.
#include "ui/ClothingDialogShared.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "misc/HexParse.h"
#include "misc/Quaternion.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinSceneDBShape.h"
#include "ui/cTSWinSimView.h"

#include <algorithm>

using namespace nTSCASCore;
using Window = ifaces::cIGZWin;

namespace {

// A window's slot 99 with its argument typed (cIGZWin::SetUserData takes a word).
class cIWindowUserData : public padslots::PurePadAfter<cIGZUnknown, 96> {
public:
    virtual void SetUserWindow(void *window) = 0; // slot 99
};

// What the skins of a part are attached to a model under (nGZSceneGraph::UndoSkinsWithWord).
constexpr uint32_t kTopAndBottomSkins = 3;
constexpr uint32_t kBodySkins[] = {7, 8};

} // namespace

uint32_t __cdecl OutfitCategoryOfIndex(uint32_t index)
{
    switch (index) {
    case 1: return kCategorySkinTone;
    case 2: return kCategorySwimwear;
    case 3: return kCategoryAthletic;
    case 4: return kCategoryFormal;
    case 5: return kCategorySleepwear;
    case 6: return kCategoryTryOn;
    case 8: return kCategoryMaternity;
    case 9: return 0x2; // the other kinds of everyday clothes
    case 10: return 0x4;
    case 11: return kCategoryUnderwear;
    case 13: return kCategoryOuterwear;
    default: return kCategoryCasual1;
    }
}

bool __cdecl SetUserDataOfTreeVisitor(Window *, uint32_t, Window *window, void *userWindow)
{
    reinterpret_cast<cIWindowUserData *>(window)->SetUserWindow(userWindow);
    window->VisitChildren(::cIGZWin::kIid, reinterpret_cast<void *>(&SetUserDataOfTreeVisitor), userWindow);
    return true;
}

void __cdecl SetUserDataOfTree(Window *window, Window *userWindow)
{
    SetUserDataOfTreeVisitor(static_cast<Window *>(window->GetParent()), window->GetID(), window, userWindow);
}

namespace clothing {

bool Contains(const KeyVector &keys, const Key &key)
{
    return std::any_of(keys.begin(), keys.end(), [&key](const Key &other) { return SameKey(other, key); });
}

bool LoadSkin(const Key &key, SkinEntryRef &skin)
{
    // Whether it was read is the answer's low byte.
    return static_cast<uint8_t>(
               PersistSystem()->GetResource(&key.type, cITSSkinEntry::kInterfaceId, skin.AsPPVoid(), 0, 0)) != 0;
}

bool FindSkin(const Key &key, SkinEntryRef &skin)
{
    return SkinCatalog()->ApplyEntry(AsSkinKey(&key), cITSSkinEntry::kInterfaceId, skin.AsPPVoid());
}

Key DefaultSkinTone()
{
    Key skinTone;
    hexparse::ParseGuidText(&skinTone, "6eea47c7-8a35-4be7-9242-dcd082f53b55");
    return skinTone;
}

void SetSkinTone(Outfit *outfit, const Key &skinTone)
{
    static_cast<outfit::SkinToneSetter *>(static_cast<cIGZUnknown *>(outfit))->SetSkinTone(skinTone);
}

void AddPartKeys(Outfit *outfit, uint32_t part, uint32_t category, const KeyVector &keys)
{
    for (const Key &key : keys) outfit->AddPartKey(part, category, key);
}

void AppendPartKeys(KeyVector &keys, Outfit *outfit, uint32_t part, uint32_t category)
{
    if (const KeyVector *worn = outfit->FindPartKeys(part, category)) keys.insert(keys.end(), worn->begin(), worn->end());
}

void ShowTryOnParts(cITSWinSimView *view, Outfit *outfit, uint32_t part)
{
    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> model;
    if (!view->QueryOutfitInterface(nGZSceneGraph::cICompositionTreeNode::kIid, model.AsPPVoid())) return;
    auto *attacher = static_cast<outfit::PartsAttacher *>(static_cast<cIGZUnknown *>(outfit));
    if (part == kPartTop || part == kPartBottom) {
        nGZSceneGraph::UndoSkinsWithWord(model.Get(), kTopAndBottomSkins);
        attacher->AttachParts(model.Get(), kCategoryTryOn, kPartTop | kPartBottom, 1, 0);
    } else if (part == kPartBody) {
        for (const uint32_t skins : kBodySkins) nGZSceneGraph::UndoSkinsWithWord(model.Get(), skins);
        attacher->AttachParts(model.Get(), kCategoryTryOn, kPartBody, 1, 0);
    }
    view->ApplyBodyMorphs();
}

void TurnView(cITSWinSimView *view, const cTSUIPropertyTable &properties)
{
    static constexpr float kUp[3] = {0.0f, 0.0f, 1.0f};
    const float angle = properties.GetFloat("kZAxisRotation");
    if (angle == 0.0f) return;
    const math::Quaternion turn = math::Quaternion::FromAxisHalfAngle(kUp, angle * 0.5f);
    view->AsShape()->SetViewerRotation(&turn.x);
}

cITSFamily *FamilyOf(cITSPerson *person)
{
    auto *families = reinterpret_cast<cITSFamilyManager *>(TSGlobals()->GetFamilyManager());
    if (families == nullptr) return nullptr;
    return families->GetFamily(static_cast<int16_t>(person->GetPersonData(kPersonDataFamily, 1)));
}

KeyVector OwnedClothes(cITSFamily *family)
{
    KeyVector keys;
    ServiceRefVector objects{};
    family->CollectObjectsOfGroup1(&objects);
    for (void **object = objects.mFirst; object != objects.mLast; ++object) {
        if (*object == nullptr) continue;
        cRZAutoRefCount<cIOwnedClothes> clothes;
        if (static_cast<cIGZUnknown *>(*object)->QueryInterface(cIOwnedClothes::kIid, clothes.AsPPVoid())) {
            keys.push_back(*clothes->GetSkinKey());
        }
    }
    objects.ReleaseAndFree();
    return keys;
}

bool LoadDialogWindow(uint32_t script, cIGZWinProc *procedure)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    const bool loaded = LoadUIScript(script, nullptr, nullptr, controls.AsOut(), true); // `controls` is set at the `;`
    if (!loaded || !controls) return false;
    controls->SetOwnsWindows(false);
    auto *window = reinterpret_cast<Window *>(controls->GetWindowAt(0));
    if (window == nullptr) return false;
    if (auto *parent = static_cast<Window *>(window->GetParent())) parent->RemoveChild(window);
    cRZAutoRefCount<cIGZWinProcHost> host;
    return window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid()) && host->SetWinProc(procedure);
}

} // namespace clothing
