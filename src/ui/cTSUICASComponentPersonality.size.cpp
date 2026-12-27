// cTSUICASComponentPersonality (src/ui/cTSUICASComponentPersonality.h).
#include "ui/cTSUICASComponentPersonality.h"

#include "game/vtable.h"
#include "gz/cGZBuffer.h"
#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesD.h"  // FindChildAndSetEnabled
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h" // GZCOM
#include "rz/TopCallersA.h"   // SetWindowEnabled
#include "ts/ZodiacNames.h"
#include "ts/cTSAttractionManager.h"
#include "ts/cTSGeneticsManager.h" // zodiac
#include "ui/ClothingDialogShared.h" // kUIImageGroup
#include "ui/GZWinHelpers.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/ZodiacMatches.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIPaintingService.h" // ui_image
#include "ui/cTSUISimEditor.h"
#include "ui/cTSWinProcSelectTurnOnOffDialog.h"

#include <algorithm>
#include <bit>
#include <initializer_list>
#include <iterator>

#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentPersonality_vftable=??_7cTSUICASComponentPersonality@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentPersonality_handler_vftable=??_7cTSUICASComponentPersonality@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentPersonality_component_vftable=??_7cTSUICASComponentPersonality@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICASComponentPersonality_filter_vftable=??_7cTSUICASComponentPersonality@nTSUICAS@@6BcIGZWinMessageFilter@@@")

extern "C" const OwnedVTable ts2_cTSUICASComponentPersonality_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentPersonality_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentPersonality_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponentPersonality_filter_vftable;

namespace nTSUICAS {

const void *cTSUICASComponentPersonality::OwnVTable() { return &ts2_cTSUICASComponentPersonality_vftable; }
const void *cTSUICASComponentPersonality::OwnHandlerVTable() { return &ts2_cTSUICASComponentPersonality_handler_vftable; }
const void *cTSUICASComponentPersonality::OwnComponentVTable() { return &ts2_cTSUICASComponentPersonality_component_vftable; }
const void *cTSUICASComponentPersonality::OwnFilterVTable() { return &ts2_cTSUICASComponentPersonality_filter_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentPersonality::Create() { return new cTSUICASComponentPersonality; }

cTSUICASComponentPersonality::cTSUICASComponentPersonality() {}

cTSUICASComponentPersonality::~cTSUICASComponentPersonality() noexcept {}

namespace {

using Panel = cTSUICASComponentPersonality;

constexpr uint32_t kDescriptionScript = 0xcb980e91;
constexpr uint32_t kAspirationCount = 9;
constexpr int32_t kGrowUpAspiration = 0x40;
constexpr int32_t kTraitSteps = 10;
constexpr int32_t kPointValue = 100;

// The settings of the panel's script; the signs' are their pictures.
constexpr const char *kMostTraitValue = "kMaxPersonalityTraitValue";
constexpr const char *kMostTraitTotal = "kMaxPersonalityTraitsValue";
constexpr const char *kSignPictureSettings[kZodiacSignCount] = {
    "kZodiacAriesBMP", "kZodiacTaurusBMP",  "kZodiacGeminiBMP",     "kZodiacCancerBMP",    "kZodiacLeoBMP",      "kZodiacVirgoBMP",
    "kZodiacLibraBMP", "kZodiacScorpioBMP", "kZodiacSagitariusBMP", "kZodiacCapricornBMP", "kZodiacAquariusBMP", "kZodiacPiscesBMP",
};
constexpr uint32_t kAttractedPictures[] = {0x4cdc59f0, 0x4cdc59f1};
constexpr uint32_t kRepelledPictures[] = {0xecdc5980, 0xecdc5981};

constexpr uint32_t kPageButtons[] = {Panel::kTraitsPageButton, Panel::kAttractionsPageButton};
constexpr uint32_t kPages[] = {0x2fa06310, 0x2fa06311};

// The windows of an attraction's place.
struct AttractionPlace {
    uint32_t mEmptyButton;  // shown without an attraction
    uint32_t mFilledButton; // and with one, with its picture
    uint32_t mPicture;
};
constexpr AttractionPlace kPlaces[Panel::kAttractions] = {
    {0x8002, 0x8004, 0x8003}, {0x9002, 0x9004, 0x9003}, {0xa002, 0xa004, 0xa003}};

// The words of the Person Data block with the traits, in the order the editor numbers them. The genetics' functions about
// the signs take such a block; these are its first words.
constexpr uint32_t kTraitData[Panel::kTraits] = {6, 2, 5, 7, 3}; // outgoing, nice, playful, neat, active
constexpr uint32_t kPersonDataWords = 8;

cITSAttractionManager *AttractionManager()
{
    return static_cast<cITSAttractionManager *>(TSGlobals()->GetAttractionManager());
}

// Makes the bar; false, with nothing in `bar`, when the class is not there.
bool MakeBar(cRZAutoRefCount<cITSWinProcStepFillBar> &bar)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(cITSWinProcStepFillBar::kClassId, cITSWinProcStepFillBar::kIid,
                                                        bar.AsPPVoid())) != 0;
}

void AttachBar(Panel &panel, uint32_t id, cITSWinProcStepFillBar *bar)
{
    cRZAutoRefCount<cIGZWinGen> window;
    if (panel.GetChildInterfaceRecursive(id, cIGZWinGen::kIID, window.AsPPVoid())) window->SetWinProc(bar->AsWinProc());
}

// The sound of a trait that has just that many full points.
void PlayPointsSound(int32_t value)
{
    const uint32_t sounds[] = {ts2_rva_10de5ac, ts2_rva_10de5b0, ts2_rva_10de5b4, ts2_rva_10de5b8, ts2_rva_10de5bc,
                               ts2_rva_10de5c0, ts2_rva_10de5c4, ts2_rva_10de5c8, ts2_rva_10de5cc, ts2_rva_10de5d0};
    const int32_t points = value / kPointValue;
    if (value % kPointValue != 0 || points < 1 || points > static_cast<int32_t>(std::size(sounds))) return;
    if (cIGZSndSys *const system = GetCachedSoundSystem()) system->PostEvent(1, sounds[points - 1], 0, 0, 0);
}

} // namespace

bool cTSUICASComponentPersonality::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUICASComponentPersonality::kIid) return cTSUICASComponent::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUICASComponentPersonality *>(this);
    cTSUICASComponentPersonality::AddRef();
    return true;
}

bool cTSUICASComponentPersonality::DoMessage(cGZMessage *message)
{
    const WindowMessage &command = *AsWindowMessage(message);
    if (command.id != WindowMessage::kCommand) return cTSUICASComponent::DoMessage(message);

    switch (static_cast<uint32_t>(command.param1)) {
    case kShowPage:
        if (command.param2 == 3 || command.param2 == 4)
            OnPageButton(kTraitsPageButton);
        else if (command.param2 == 5)
            OnPageButton(kAttractionsPageButton);
        return true;
    case cITSWinProcFillBar::kValueChanged:
        if (command.object2) PlayPointsSound(static_cast<cITSWinProcFillBar *>(command.object2)->GetValue());
        break;
    case cITSWinProcFillBar::kDragEnded:
        if (mTraitsChanged) mSimEditor->RecordUndoStep(kChangedPersonality);
        mTraitsChanged = false;
        break;
    case cITSWinProcFillBar::kValuePointedAt: {
        // A trait's button hides while the player points at no points.
        cRZAutoRefCount<cITSWinProcStepFillBar> bar;
        auto *const sender = static_cast<cIGZUnknown *>(command.object2);
        if (sender && sender->QueryInterface(cITSWinProcStepFillBar::kIid, bar.AsPPVoid())) {
            const uint32_t others = bar->GetFlags() & ~cITSWinProcStepFillBar::kShowButton;
            bar->SetFlags(command.param3 ? others | cITSWinProcStepFillBar::kShowButton : others);
        }
        break;
    }
    default: break;
    }
    return cTSUICASComponent::DoMessage(message);
}

bool cTSUICASComponentPersonality::Init(cITSUISimEditor *editor)
{
    cTSUICASComponent::Init(editor);
    const int32_t mostPoints = mProperties.GetInt(kMostTraitValue);
    for (uint32_t i = 0; i < kTraits; ++i) {
        cRZAutoRefCount<cITSWinProcStepFillBar> &bar = mTraitBars[i];
        if (bar || !MakeBar(bar)) continue;
        bar->SetFlags(cITSWinProcStepFillBar::kShowButton | cITSWinProcStepFillBar::kKeepInLimits |
                      cITSWinProcStepFillBar::kClickLowers);
        bar->SetOrientation(cITSWinProcFillBar::kHorizontal);
        bar->SetStyle(cITSWinProcFillBar::kFromLeft);
        bar->SetMin(0);
        bar->SetMax(mostPoints);
        bar->SetStep(kTraitSteps);
        bar->SetEditable(true);
        bar->SetHostWindow(Self());
        AttachBar(*this, kTraitBars | i, bar.Get());
    }
    if (!mPointsLeftBar && MakeBar(mPointsLeftBar)) {
        mPointsLeftBar->SetOrientation(cITSWinProcFillBar::kVertical);
        mPointsLeftBar->SetStyle(cITSWinProcFillBar::kFromBottom);
        mPointsLeftBar->SetHostWindow(Self());
        mPointsLeftBar->SetMin(0);
        mPointsLeftBar->SetMax(mProperties.GetInt(kMostTraitTotal));
        mPointsLeftBar->SetStep(mPointsLeftBar->GetMax());
        mPointsLeftBar->SetEditable(false);
        AttachBar(*this, kPointsLeftBar, mPointsLeftBar.Get());
    }

    for (uint32_t i = 1; i <= kAspirationCount; ++i)
        SetButtonHandler(kAspirationButtons | i, static_cast<cTSUIButtonHandler>(&cTSUICASComponentPersonality::OnAspirationButton));
    for (uint32_t sign = 1; sign <= kZodiacSignCount; ++sign)
        SetButtonHandler(kSignButtons | sign, static_cast<cTSUIButtonHandler>(&cTSUICASComponentPersonality::OnSignButton));
    for (const uint32_t button : kPageButtons)
        SetButtonHandler(button, static_cast<cTSUIButtonHandler>(&cTSUICASComponentPersonality::OnPageButton));
    for (const AttractionPlace &place : kPlaces) {
        for (const uint32_t button : {place.mEmptyButton, place.mFilledButton})
            SetButtonHandler(button, static_cast<cTSUIButtonHandler>(&cTSUICASComponentPersonality::OnAttractionButton));
    }
    std::ranges::fill(mAttractions, kNoAttraction);
    return true;
}

bool cTSUICASComponentPersonality::Shutdown()
{
    for (auto &bar : mTraitBars) bar = nullptr;
    mPointsLeftBar = nullptr;
    return cTSUICASComponent::Shutdown();
}

bool cTSUICASComponentPersonality::Update(uint32_t time)
{
    cTSUICASComponent::Update(time);
    if (TakeTraits()) mTraitsChanged = true;
    return true;
}

bool cTSUICASComponentPersonality::Open()
{
    ifaces::cIGZWin *const window = Self();
    const bool wasActive = IsActive();
    mTraitsChanged = false;
    if (!wasActive || mItemsChanged) {
        SetItemsChanged(false);
        // The number of the highest aspiration's button; the next one's for a Sim with two aspirations.
        const int32_t aspiration = mSimEditor->GetAspiration();
        const auto button = aspiration ? static_cast<uint32_t>(std::bit_width(static_cast<uint32_t>(2 * aspiration - 1))) : 0;
        const bool tooYoung = IsTooYoungToChoose();
        SetChildFlagNotify(window, kGrowUpControls, tooYoung, 0);
        SetChildFlagNotify(window, kAspirationControls, !tooYoung, 0);
        if (tooYoung)
            FindChildAndSetEnabled(window, kGrowUpButton, true);
        else
            GZWinEnableOnlyInRange(window, kAspirationButtons | 1, kAspirationCount, kAspirationButtons | button);
        std::ranges::fill(mAttractions, kNoAttraction);
        SetWindowEnabled(window, kAttractionsPageButton, !tooYoung);
        if (!wasActive || tooYoung) OnPageButton(kTraitsPageButton);
    }
    for (uint32_t i = 0; i < kTraits; ++i) {
        ShowTrait(i);
        mTraitBars[i]->SetChanged(false);
    }
    TakeTraits();
    ShowStarSign();
    ShowAttractions();
    return cTSUICASComponent::Open();
}

bool cTSUICASComponentPersonality::Close()
{
    if (mDescription) {
        mDescription->AsPopup()->DestroyWindow();
        mDescription = nullptr;
    }
    return cTSUICASComponent::Close();
}

void cTSUICASComponentPersonality::NotifyPanels(uint32_t event)
{
    cTSUICASComponent::NotifyPanels(event);
    if (event == 0) return;
    SetItemsChanged(true);
    Open();
}

void cTSUICASComponentPersonality::OnPageButton(uint32_t buttonId)
{
    const uint32_t shown = buttonId == kAttractionsPageButton ? 1 : 0;
    for (uint32_t i = 0; i < std::size(kPages); ++i) SetChildFlagNotify(Self(), kPages[i], i == shown, 0);
    GZWinEnableOnlyFromList(Self(), kPageButtons, std::size(kPageButtons), buttonId);
}

// ---- the aspiration ----

bool cTSUICASComponentPersonality::IsTooYoungToChoose()
{
    switch (mSimEditor->GetAgeCode()) {
    case kEditorTeen:
    case kEditorAdult:
    case kEditorYoungAdult:
    case kEditorElder: return false;
    default: return true;
    }
}

void cTSUICASComponentPersonality::OnAspirationButton(uint32_t buttonId)
{
    const bool tooYoung = IsTooYoungToChoose();
    int32_t aspiration = kGrowUpAspiration;
    if (tooYoung) {
        FindChildAndSetEnabled(Self(), buttonId, true);
    } else {
        aspiration = 1 << ((buttonId & ~kAspirationButtons) - 1);
        mSimEditor->SetAspiration(static_cast<int16_t>(aspiration));
        GZWinEnableOnlyInRange(Self(), kAspirationButtons | 1, kAspirationCount, buttonId);
        mSimEditor->RecordUndoStep(kChangedPersonality);
    }
    ShowDescription(aspiration, tooYoung);
}

// The callout about the aspiration, beside its controls.
void cTSUICASComponentPersonality::ShowDescription(int32_t aspiration, bool tooYoung)
{
    if (!mDescription) {
        mDescription = new cTSWinProcAspirationDescription(kDescriptionScript);
        if (!mDescription->AsPopup()->LoadWindow()) mDescription = nullptr;
        if (!mDescription) return;
    }
    if (ifaces::cIGZWin *const anchor = GetChildWindowFromIDRecursive(kDescriptionAnchor)) {
        const cGZRect &area = *As<cGZRect>(anchor->GetScreenAreaPtr());
        mDescription->AsPopup()->SetAnchorPosition(area.left, area.bottom, anchor->GetWidth());
    }
    ifaces::cIGZWin *controls = GetChildWindowFromIDRecursive(tooYoung ? kGrowUpControls : kAspirationControls);
    if (!controls) controls = Self();
    mDescription->AsPopup()->SetParentWindow(As<cIGZUnknown>(controls));
    mDescription->AsPopup()->SetAvoidRect(controls->GetScreenAreaPtr());
    mDescription->SetAspiration(static_cast<uint32_t>(aspiration));
    mDescription->SetDescribesAspiration(true);
    mDescription->AsPopup()->Show();
}

// ---- the traits and the star sign ----

void cTSUICASComponentPersonality::ShowTrait(uint32_t trait)
{
    cITSWinProcStepFillBar &bar = *mTraitBars[trait].Get();
    bar.SetUpperLimit(bar.GetMax());
    bar.SetValue(mSimEditor->GetPersonality(static_cast<uint16_t>(trait)), false, false);
}

bool cTSUICASComponentPersonality::TakeTraits()
{
    bool changed = false;
    int32_t left = mProperties.GetInt(kMostTraitTotal);
    for (uint16_t i = 0; i < kTraits; ++i) {
        if (mSimEditor->GetPersonality(i) != mTraitBars[i]->GetValue()) {
            mSimEditor->SetPersonality(i, static_cast<int16_t>(mTraitBars[i]->GetValue()));
            changed = true;
        }
        left -= mSimEditor->GetPersonality(i);
    }
    if (left < 0) {
        // The trait the player has moved gives back the points that there are not.
        const auto moved = std::ranges::find_if(mTraitBars, [](const auto &bar) { return bar->IsChanged(); });
        if (moved != std::end(mTraitBars)) {
            const auto trait = static_cast<uint16_t>(moved - std::begin(mTraitBars));
            mSimEditor->SetPersonality(trait, static_cast<int16_t>(mSimEditor->GetPersonality(trait) + left));
            (*moved)->SetValue(mSimEditor->GetPersonality(trait), false, false);
            changed = true;
        }
        left = 0;
    }

    uint16_t personData[kPersonDataWords] = {};
    for (uint16_t i = 0; i < kTraits; ++i) {
        personData[kTraitData[i]] = static_cast<uint16_t>(mSimEditor->GetPersonality(i));
        mTraitBars[i]->SetUpperLimit(mTraitBars[i]->GetValue() + left);
        mTraitBars[i]->SetChanged(false);
    }
    mPointsLeftBar->SetValue(left, false, false);

    const auto sign = static_cast<int16_t>(nTSGenetics::zodiac::NearestTo(personData));
    if (sign == mSimEditor->GetStarSign()) return changed;
    mSimEditor->SetStarSign(sign);
    ShowStarSign();
    return true;
}

void cTSUICASComponentPersonality::OnSignButton(uint32_t buttonId)
{
    const auto sign = static_cast<int16_t>(buttonId);
    if (sign != mSimEditor->GetStarSign()) {
        mSimEditor->SetStarSign(sign);
        uint16_t personData[kPersonDataWords] = {};
        nTSGenetics::zodiac::StoreTraits(personData, static_cast<uint16_t>(mSimEditor->GetStarSign()));
        for (uint16_t i = 0; i < kTraits; ++i) {
            mSimEditor->SetPersonality(i, static_cast<int16_t>(personData[kTraitData[i]]));
            if (mTraitBars[i]) ShowTrait(i);
        }
        mSimEditor->QueueEvent(cTSUISimEditor::kZodiacChanged, 0);
        // The panel has shown the change itself.
        const int32_t changes = mSimEditor->GetChanges();
        mSimEditor->ClearChanged();
        mSimEditor->MarkChanged(changes & ~kChangedPersonality);
    }
    ShowStarSign();
    mSimEditor->RecordUndoStep(kChangedPersonality);
}

void cTSUICASComponentPersonality::ShowStarSign()
{
    const int16_t sign = mSimEditor->GetStarSign();
    if (const cRZAutoRefCount<ifaces::cIGZWin> text{GetChildWindowFromIDRecursive(kSignName)}) {
        cRZString name(GetZodiacSignName(sign));
        text->SetCaption(&name);
    }
    GZWinEnableOnlyInRange(Self(), kSignButtons | 1, kZodiacSignCount, kSignButtons | sign);
    for (int32_t i = 1; i <= kZodiacSignCount; ++i) SetChildFlagNotify(Self(), kSignPictures | i, i == sign, 0);
    ShowMatchingSigns();
}

void cTSUICASComponentPersonality::ShowMatchingSigns()
{
    int16_t signs[2];
    GetAttractedSigns(mSimEditor->GetStarSign(), &signs[0], &signs[1]);
    for (size_t i = 0; i < std::size(signs); ++i) ShowSignPicture(kAttractedPictures[i], signs[i]);
    GetRepelledSigns(mSimEditor->GetStarSign(), &signs[0], &signs[1]);
    for (size_t i = 0; i < std::size(signs); ++i) ShowSignPicture(kRepelledPictures[i], signs[i]);
}

void cTSUICASComponentPersonality::ShowSignPicture(uint32_t id, int16_t sign)
{
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!GetChildInterfaceRecursive(id, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> image;
    if (ui_image::LoadUIImageResource(SignPicture(sign), cIGZBuffer::kIid, image.AsPPVoid(), clothing::kUIImageGroup))
        picture->SetImage(As<cIGZLegacyImage>(image.Get()));
}

uint32_t cTSUICASComponentPersonality::SignPicture(int16_t sign) const
{
    if (sign < 1 || sign > kZodiacSignCount) return 0;
    return mProperties.GetNumber(kSignPictureSettings[sign - 1], true);
}

// ---- the attractions ----

void cTSUICASComponentPersonality::OnAttractionButton(uint32_t buttonId)
{
    const auto place = std::ranges::find_if(
        kPlaces, [buttonId](const AttractionPlace &p) { return p.mEmptyButton == buttonId || p.mFilledButton == buttonId; });
    cITSAttractionManager *const manager = AttractionManager();
    if (!manager || place == std::end(kPlaces)) return;
    int32_t &chosen = mAttractions[place - std::begin(kPlaces)];

    const cRZAutoRefCount<cTSWinProcSelectTurnOnOffDialog> dialog(new cTSWinProcSelectTurnOnOffDialog);
    const cTSWinProcSelectTurnOnOffDialog::Taken taken(std::begin(mAttractions), std::end(mAttractions));
    dialog->Run(chosen, &taken);
    const cTSAttraction *const attraction = manager->GetAttraction(static_cast<uint32_t>(dialog->GetSelected()));
    if (!attraction || chosen == static_cast<int32_t>(attraction->mIndex)) return;
    chosen = static_cast<int32_t>(attraction->mIndex);
    StoreAttractions();
}

void cTSUICASComponentPersonality::StoreAttractions()
{
    cITSAttractionManager *const manager = AttractionManager();
    if (!manager) return;
    uint16_t turnOns[3] = {};
    uint16_t turnOffs[3] = {};
    for (uint32_t i = 0; i < kAttractions; ++i) {
        const cTSAttraction *const attraction =
            mAttractions[i] >= 0 ? manager->GetAttraction(static_cast<uint32_t>(mAttractions[i])) : nullptr;
        if (!attraction) continue;
        const bool isTurnOn = i < kTurnOns;
        uint16_t *const words = isTurnOn ? turnOns : turnOffs;
        manager->SetFlag(attraction, isTurnOn, &words[0], &words[1], &words[2]);
    }
    mSimEditor->SetPersonData(kTurnOns1, static_cast<int16_t>(turnOns[0]));
    mSimEditor->SetPersonData(kTurnOns2, static_cast<int16_t>(turnOns[1]));
    mSimEditor->SetPersonData(kTurnOns3, static_cast<int16_t>(turnOns[2]));
    mSimEditor->SetPersonData(kTurnOffs1, static_cast<int16_t>(turnOffs[0]));
    mSimEditor->SetPersonData(kTurnOffs2, static_cast<int16_t>(turnOffs[1]));
    mSimEditor->SetPersonData(kTurnOffs3, static_cast<int16_t>(turnOffs[2]));
    mSimEditor->RecordUndoStep(kChangedPersonData);
    ShowAttractions();
}

void cTSUICASComponentPersonality::ShowAttractions()
{
    cITSAttractionManager *const manager = AttractionManager();
    if (!manager) return;

    // The Sim's attractions, for the places that have none yet.
    const auto addAll = [&](std::initializer_list<AttractionData> data, cTSAttractionPtrVector &attractions) {
        for (const AttractionData word : data)
            manager->GetFlaggedAttractions(word, static_cast<uint16_t>(mSimEditor->GetPersonData(word)), &attractions);
    };
    cTSAttractionPtrVector turnOns;
    addAll({kTurnOns1, kTurnOns2, kTurnOns3}, turnOns);
    cTSAttractionPtrVector turnOffs;
    addAll({kTurnOffs1, kTurnOffs2, kTurnOffs3}, turnOffs);
    auto &[first, second, turnOff] = mAttractions;
    if (!turnOns.empty() && first == kNoAttraction && (second == kNoAttraction || turnOns.size() == 2))
        first = static_cast<int32_t>(turnOns[0]->mIndex);
    if (turnOns.size() > 1 && second == kNoAttraction) second = static_cast<int32_t>(turnOns[1]->mIndex);
    if (!turnOffs.empty() && turnOff == kNoAttraction) turnOff = static_cast<int32_t>(turnOffs[0]->mIndex);

    for (uint32_t i = 0; i < kAttractions; ++i) {
        const AttractionPlace &place = kPlaces[i];
        const cTSAttraction *const attraction =
            mAttractions[i] >= 0 ? manager->GetAttraction(static_cast<uint32_t>(mAttractions[i])) : nullptr;
        if (attraction) {
            cRZAutoRefCount<cIGZBuffer> image;
            ui_image::LoadUIImageResource(attraction->mIcon, cIGZBuffer::kIid, image.AsPPVoid(), clothing::kUIImageGroup);
            const vacation_ui::TableText name(attraction->mNameTable, attraction->mNameString, attraction->mNameGroup);
            ShowAttraction(place.mFilledButton, place.mPicture, image.Get(), name.AsInterface());
            SetChildFlagNotify(Self(), place.mEmptyButton, false, 0);
        } else {
            mAttractions[i] = kNoAttraction;
            const cRZString noName;
            ShowAttraction(place.mEmptyButton, place.mPicture, nullptr, &noName);
            SetChildFlagNotify(Self(), place.mFilledButton, false, 0);
        }
    }
}

// Shows the button with `name` as its tooltip, and `image`, scaled to the picture's window, or no picture.
void cTSUICASComponentPersonality::ShowAttraction(uint32_t buttonId, uint32_t pictureId, cIGZBuffer *image,
                                                  const cIGZString *name)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (GetChildInterfaceRecursive(buttonId, cIGZWinBtn::kIID, button.AsPPVoid())) {
        button->SetTooltip(name);
        button->GetWindow()->SetVisible(true);
    }
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!GetChildInterfaceRecursive(pictureId, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    auto *const window = static_cast<cIGZWin *>(picture->GetWindow());
    cRZAutoRefCount<cIGZBuffer> scaled;
    if (image && static_cast<uint8_t>(GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, scaled.AsPPVoid()))) {
        const cGZColorType colors = image->GetNativeColorType();
        if (scaled->Init(static_cast<uint32_t>(window->GetWidth()), static_cast<uint32_t>(window->GetHeight()), colors.format,
                         colors.bits))
            ui_image::ResampleBuffer(scaled.Get(), image, 0);
    }
    if (scaled) {
        picture->SetImage(As<cIGZLegacyImage>(scaled.Get()));
        window->SetVisible(true);
    } else {
        window->Hide();
    }
}

bool __fastcall cTSUICASComponentPersonalityAdapters::QueryInterface(cTSUICASComponentPersonality *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSUICASComponentPersonality::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
