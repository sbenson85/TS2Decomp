// cTSWinProcPanelPersonality (src/ui/cTSWinProcPanelPersonality.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelPersonality.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWinBtn.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/TopCallersA.h"
#include "ts/cTSGeneticsManager.h"
#include "ui/RelationshipParts.h"
#include "ui/SimEditorCodes.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandManager.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelPersonality_Constructor=??0cTSWinProcPanelPersonality@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelPersonality_Destructor=??1cTSWinProcPanelPersonality@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPersonality_vftable=??_7cTSWinProcPanelPersonality@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPersonality_face_vftable=??_7cTSWinProcPanelPersonality@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPersonality_panel_vftable=??_7cTSWinProcPanelPersonality@@6BcITSWinProcPanelPersonality@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelPersonality_target_vftable=??_7cTSWinProcPanelPersonality@@6BcIGZMessageTarget2@@@")

using relationship_ui::kBarChanged;
using relationship_ui::kButtonClicked;

namespace {

using Panel = cTSWinProcPanelPersonality;

constexpr uint32_t kMsgObjectDeleted = 0x82; // a game message; data 1: its object id
// The interface's messages, which cTSUIBridge sends when something about the selected Sim has changed.
constexpr uint32_t kMsgTraitsChanged = 0xbabfaa73;
constexpr uint32_t kMsgBodyShapeChanged = 0x4e1797d2;

// Person data.
constexpr uint32_t kStarSignData = 0x46;
constexpr uint32_t kBodyFlagsData = 0x51;
constexpr uint32_t kFitnessData = 0x52;
constexpr uint32_t kFatFlag = 1;
constexpr uint32_t kFitFlag = 0x10;

// The traits by their number in the panel: the control, the person data of the trait and of the inherited one.
struct Trait {
    uint32_t mControl;
    uint32_t mData, mInheritedData;
};
constexpr Trait kTraitTable[Panel::kTraits] = {{Panel::kNeatBar, 5, 0x33},
                                               {Panel::kNiceBar, 2, 0x30},
                                               {Panel::kPlayfulBar, 3, 0x31},
                                               {Panel::kActiveBar, 6, 0x32},
                                               {Panel::kOutgoingBar, 7, 0x2f}};
constexpr int32_t kMostPoints = 1000; // of a trait and of the fitness
constexpr int32_t kTraitStep = 10;

constexpr uint32_t kReputationOption = 0x10000; // HasOptionBits: the pack with reputations is there

struct TextId {
    uint16_t mTable, mEntry;
    uint32_t mGroup;
};
constexpr TextId kNoReputationText = {0x321, 0x1b, 0x7fa7dc7c};

struct BarLook {
    uint32_t mOrientation, mStyle;
    int32_t mStep;
};
constexpr BarLook kTraitLook = {1, 2, kTraitStep};
constexpr BarLook kFitnessLook = {0, 1, kMostPoints};

// A new bar of 0 to kMostPoints; false, with nothing in `bar`, when the class is not there.
bool MakeBar(const BarLook &look, cRZAutoRefCount<cITSWinProcStepFillBar> &bar)
{
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cITSWinProcStepFillBar::kClassId, cITSWinProcStepFillBar::kIid,
                                                      bar.AsPPVoid())))
        return false;
    bar->SetOrientation(look.mOrientation);
    bar->SetMin(0);
    bar->SetMax(kMostPoints);
    bar->SetStep(look.mStep);
    bar->SetStyle(look.mStyle);
    return true;
}

// Shows a popup of the panel's, clear of the button that opened it.
template <class Popup>
void ShowPopupByButton(Popup *popup, cIGZWin *window, uint32_t button, cITSPerson *person)
{
    if (const cRZAutoRefCount<cIGZWin> opener{As<cIGZWin>(window->GetChildWindowFromID(button))})
        popup->AsPopup()->SetAvoidRect(opener->GetScreenAreaPtr());
    popup->SetPerson(person);
    popup->AsPopup()->SetParentWindow(As<cIGZUnknown>(window));
    popup->AsPopup()->Show();
}

// The popup, made and loaded when there is none yet; false when its window cannot be loaded.
template <class PopupClass, class Popup>
bool EnsurePopup(cRZAutoRefCount<Popup> &popup)
{
    if (popup) return true;
    popup = new PopupClass;
    if (!popup->AsPopup()->LoadWindow()) popup = nullptr;
    return static_cast<bool>(popup);
}

template <class Popup>
void ClosePopup(cRZAutoRefCount<Popup> &popup)
{
    if (!popup) return;
    popup->AsPopup()->DestroyWindow();
    popup = nullptr;
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelPersonality::cTSWinProcPanelPersonality()
{
    mWindowMessages.mIds.insert(kMsgTraitsChanged);
    mWindowMessages.mIds.insert(kMsgBodyShapeChanged);
    mMessageIds.insert(kMsgObjectDeleted);
}

cTSWinProcPanelPersonality::~cTSWinProcPanelPersonality() noexcept {}

cITSWinProcPanelPersonality *__cdecl cTSWinProcPanelPersonality::Create() { return new cTSWinProcPanelPersonality; }

uint32_t __cdecl cTSWinProcPanelPersonality::GetClassId() { return kClassId; }

bool cTSWinProcPanelPersonality::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kMessageTargetIid) *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else if (riid == cITSWinProcPanelPersonality::kIid) *ppv = static_cast<cITSWinProcPanelPersonality *>(this);
    else return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelPersonality::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message) || !PanelWindow()) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    for (uint32_t i = 0; i < kTraits; ++i) AttachTraitBar(window, kTraitTable[i].mControl, i);
    mSigns.Load();
    AttachFitnessBar();
    if (!static_cast<uint8_t>(appinit::HasOptionBits(kReputationOption))) DisableReputation();
    return true;
}

void cTSWinProcPanelPersonality::AttachFitnessBar()
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (PanelWindow()->GetChildInterface(kFitnessBar, cIGZWinGen::kIID, host.AsPPVoid()) &&
        MakeBar(kFitnessLook, mFitnessBar))
        host->SetWinProc(mFitnessBar->AsWinProc());
}

void cTSWinProcPanelPersonality::DisableReputation()
{
    SetWindowEnabled(PanelWindowArg(), kReputationButton, 0);
    cRZAutoRefCount<cIGZWinBtn> button;
    if (PanelWindow()->GetChildInterface(kReputationButton, cIGZWinBtn::kIID, button.AsPPVoid())) {
        const vacation_ui::TableText text(kNoReputationText.mTable, kNoReputationText.mEntry, kNoReputationText.mGroup);
        button->SetTooltip(text.AsInterface());
    }
}

bool cTSWinProcPanelPersonality::AttachTraitBar(ifaces::cIGZWin *window, uint32_t control, uint32_t index)
{
    if (!window) return false;
    cRZAutoRefCount<cIGZWinGen> host;
    cRZAutoRefCount<cITSWinProcStepFillBar> bar;
    if (!As<cIGZWin>(window)->GetChildInterface(control, cIGZWinGen::kIID, host.AsPPVoid()) || !MakeBar(kTraitLook, bar))
        return false;
    bar->SetEditable(TSGlobals()->TestingCheatsEnabled());
    bar->SetHostWindow(window);
    if (!host->SetWinProc(bar->AsWinProc())) return false;
    bar->SetValue(0, false, false);
    bar->SetChanged(false);

    cRZAutoRefCount<cIGZWinGen> inheritedHost;
    cRZAutoRefCount<cITSWinProcStepFillBar> inheritedBar;
    if (!As<cIGZWin>(host->GetWindow())->GetChildInterface(kInheritedBar, cIGZWinGen::kIID, inheritedHost.AsPPVoid()) ||
        !MakeBar(kTraitLook, inheritedBar) || !inheritedHost->SetWinProc(inheritedBar->AsWinProc()))
        return false;
    mTraitBars[index] = bar;
    mInheritedBars[index] = inheritedBar;
    return true;
}

bool cTSWinProcPanelPersonality::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mFitnessBar = nullptr;
    mPerson = nullptr;
    for (int i = 0; i < kTraits; ++i) {
        mTraitBars[i] = nullptr;
        mInheritedBars[i] = nullptr;
    }
    ClosePopup(mBiography);
    ClosePopup(mReputation);
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

bool cTSWinProcPanelPersonality::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (IsWindowVisibleInHierarchy(As<cIGZWin>(window))) {
        switch (message->id) {
        case kBarChanged:
        case kMsgTraitsChanged: UpdateTraits(); return true;
        case kMsgBodyShapeChanged: UpdateBodyShape(); return true;
        default: break;
        }
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcPanelPersonality::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 == kBarChanged) return UpdateTraits();
    if (message->param1 != kButtonClicked) return false;
    switch (message->param2) {
    case kBiographyButton: ShowBiography(); return true;
    case kReputationButton: ShowReputation(); return true;
    default: return false;
    }
}

bool cTSWinProcPanelPersonality::DoMessage(void *message)
{
    if (!IsWindowVisibleInHierarchy(PanelWindow()) || !message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid()) ||
        standard->GetType() != kMsgObjectDeleted)
        return false;
    if (mPerson && static_cast<int16_t>(mPerson->GetSimObject()->GetObjectId()) ==
                       static_cast<int32_t>(standard->GetData1()))
        mPerson = nullptr;
    return true;
}

void cTSWinProcPanelPersonality::SetWantsShown(uint32_t look)
{
    if (!PanelWindow()) return;
    SetChildFlagNotify(PanelWindowArg(), kWantsHiddenBackground, static_cast<uint8_t>(look) ^ 1u, 0);
    SetChildFlagNotify(PanelWindowArg(), kWantsShownBackground, look, 0);
}

// ---- the popups ------------------------------------------------------------------------------------------------------

void cTSWinProcPanelPersonality::ShowBiography()
{
    if (!PanelWindow() || !mPerson || !EnsurePopup<cTSWinProcSimBioPopup>(mBiography)) return;
    ShowPopupByButton(mBiography.Get(), PanelWindow(), kBiographyButton, mPerson.Get());
}

void cTSWinProcPanelPersonality::ShowReputation()
{
    if (!PanelWindow() || !mPerson || !EnsurePopup<cTSWinProcReputationDialog>(mReputation)) return;
    ShowPopupByButton(mReputation.Get(), PanelWindow(), kReputationButton, mPerson.Get());
}

void cTSWinProcPanelPersonality::HideBiography()
{
    if (mBiography) mBiography->AsPopup()->Hide();
}

// ---- the Sim ---------------------------------------------------------------------------------------------------------

void cTSWinProcPanelPersonality::UnidentifiedPanel4()
{
    cITSGlobals *const globals = TSGlobals();
    if (globals && globals->GetUIBridge())
        mPerson = static_cast<cITSUIBridge *>(globals->GetUIBridge())->GetSelectedPerson();
    UpdateTraits();
    UpdateBodyShape();
    HideBiography();
}

bool cTSWinProcPanelPersonality::UpdateBodyShape()
{
    if (!PanelWindow() || !mPerson) return false;
    const int16_t fitness = PersonData(kFitnessData);
    if (mFitnessBar) mFitnessBar->SetValue(kMostPoints - fitness, false, false);
    const uint32_t flags = mPerson->GetPersonData(kBodyFlagsData, 1);
    const bool fat = (flags & kFatFlag) != 0;
    const bool fit = (flags & kFitFlag) != 0;
    SetChildFlagNotify(PanelWindowArg(), kFitMark, fit, 0);
    SetChildFlagNotify(PanelWindowArg(), kNormalMark, !fat && !fit, 0);
    SetChildFlagNotify(PanelWindowArg(), kFatMark, fat, 0);
    return true;
}

bool cTSWinProcPanelPersonality::UpdateTraits()
{
    if (!PanelWindow() || !mPerson) return false;
    bool changed = false;
    for (uint32_t i = 0; i < kTraits; ++i) {
        if (UpdateTrait(i, kTraitTable[i].mData, kTraitTable[i].mInheritedData)) changed = true;
    }
    int16_t sign = PersonData(kStarSignData);
    if (changed || !IsStarSign(sign)) {
        sign = nTSGenetics::zodiac::NearestTo(mPerson->GetPersonDataTable());
        mPerson->SetPersonData(kStarSignData, static_cast<uint16_t>(sign), 1);
    }
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (PanelWindow()->GetChildInterface(kSignPicture, cIGZWinBitmap::kIID, picture.AsPPVoid()))
        picture->SetImage(reinterpret_cast<cIGZLegacyImage *>(mSigns.GetImage(sign)));
    cRZAutoRefCount<cIGZWinBtn> button;
    if (PanelWindow()->GetChildInterface(kSignButton, cIGZWinBtn::kIID, button.AsPPVoid()))
        button->SetTooltip(mSigns.GetName(sign)->AsInterface());
    return true;
}

bool cTSWinProcPanelPersonality::UpdateTrait(uint32_t index, uint32_t traitData, uint32_t inheritedData)
{
    if (!mPerson) return false;
    bool changed = false;
    if (cITSWinProcStepFillBar *const bar = mTraitBars[index].Get()) {
        changed = bar->IsChanged();
        if (changed) mPerson->SetPersonData(traitData, bar->GetValue(), 1);
        bar->SetValue(PersonData(traitData), false, false);
        bar->SetChanged(false);
    }
    if (mInheritedBars[index]) mInheritedBars[index]->SetValue(PersonData(inheritedData), false, false);
    return changed;
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPanelPersonalityAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall Adapters::UnidentifiedPanel4(Self *self) { self->Self::UnidentifiedPanel4(); }
void __fastcall Adapters::SetWantsShown(cITSWinProcUCPSubPanel *face, void *, uint32_t look)
{
    static_cast<Self *>(face)->Self::SetWantsShown(look);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
bool __fastcall Adapters::AttachTraitBar(Self *self, void *, ifaces::cIGZWin *window, uint32_t control, uint32_t index)
{
    return self->AttachTraitBar(window, control, index);
}
void __fastcall Adapters::ShowBiography(Self *self) { self->ShowBiography(); }
void __fastcall Adapters::ShowReputation(Self *self) { self->ShowReputation(); }
void __fastcall Adapters::HideBiography(Self *self) { self->HideBiography(); }
bool __fastcall Adapters::UpdateBodyShape(Self *self) { return self->UpdateBodyShape(); }
bool __fastcall Adapters::UpdateTraits(Self *self) { return self->UpdateTraits(); }
bool __fastcall Adapters::UpdateTrait(Self *self, void *, uint32_t index, uint32_t traitData, uint32_t inheritedData)
{
    return self->UpdateTrait(index, traitData, inheritedData);
}
