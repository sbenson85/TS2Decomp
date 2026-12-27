// cTSWinProcSecondaryAspirationChooser (src/ui/cTSWinProcSecondaryAspirationChooser.h). Built /O1 as the game's.
#include "ui/cTSWinProcSecondaryAspirationChooser.h"

#include "app/AppInit.h" // IsOptionSet
#include "game/vtable.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZTimerService.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "ifaces/cITSPerson.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/TopCallersA.h"
#include "rz/cRZCmdLine.h"
#include "simantics/cTSBehavior.h"
#include "ts/NeighborQueries.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSWantSimulator.h" // WantGetSecondaryAspiration
#include "ui/GZWinHelpers.h"
#include "ui/UINameText.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcBusinessRewardPopup.h" // popup_picture
#include "ui/cTSWinProcLTARewards.h"          // lifetime_benefits
#include "ui/cTSWinProcSetAspirationDialog.h" // aspiration, SetSecondaryAspiration
#include "ui/cTSWinProcThumbnail.h"
#include "ui/cTSWinProcWantsCatalog.h"

#include <algorithm>
#include <iterator>

#pragma comment(linker, "/alternatename:_cTSWinProcSecondaryAspirationChooser_Constructor=??0cTSWinProcSecondaryAspirationChooser@@QAE@PAVcITSNeighbor@@@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcSecondaryAspirationChooser_Destructor=??1cTSWinProcSecondaryAspirationChooser@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSecondaryAspirationChooser_vftable=??_7cTSWinProcSecondaryAspirationChooser@@6BcTSWinProcBaseUIDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSecondaryAspirationChooser_face_vftable=??_7cTSWinProcSecondaryAspirationChooser@@6BcITSWinProcSecondaryAspirationChooser@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSecondaryAspirationChooser_filter_vftable=??_7cTSWinProcSecondaryAspirationChooser@@6BcIGZWinMessageFilter@@@")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kWinFlagEnabled = 2;
constexpr uint32_t kWinFlagCenter = 0x2000;

// Windows of the script.
constexpr uint32_t kPanelWindow = 0x0da39a45;
constexpr uint32_t kNameWindow = 0x2d9b8e78;
constexpr uint32_t kPortraitWindow = 0x2d9c8c9e;
constexpr uint32_t kWantsWindow = 0xcda395bb;
constexpr uint32_t kTitleText = 0x4d9b8e8f;
constexpr uint32_t kDescriptionText = 0xcda394ca;
constexpr uint32_t kPanelBackground = 1;
constexpr uint32_t kBenefitButtonIds[] = {0x8002, 0x9002, 0xa002};
constexpr uint32_t kBenefitIconIds[] = {0x8003, 0x9003, 0xa003};
// The number (from 1) of the benefit whose button has this id: 0x8002, 0x9002 and 0xa002 differ in this digit.
constexpr int32_t BenefitOfButton(uint32_t id) { return static_cast<int32_t>((id >> 12) & 0xf) - 7; }

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kAspirationTexts = 0x91;
constexpr uint16_t kNamePrompts = 0xc9;

// Person data words.
constexpr uint32_t kDataAspiration = 0x2e;
constexpr uint32_t kDataGender = 0x41;
constexpr uint16_t kFemale = 1;

constexpr uint32_t kOptionNightlife = 2; // the option bit of the expansion that brought the pleasure aspiration
constexpr uint32_t kRightOfAvoidRect = 0x10; // cTSWinProcPopup::mAlignFlags
constexpr int32_t kBenefitsPerAspiration = 4; // the first is the aspiration's own

cRZString LoadText(uint16_t table, uint16_t entry) { return vacation_ui::TableText(table, entry, kTextGroup).mString; }

// The button of an aspiration that has one; 0 for the others: growing up cannot be chosen.
uint32_t ButtonOf(int16_t aspiration)
{
    constexpr uint32_t kFirst = cTSWinProcSecondaryAspirationChooser::kFirstAspirationButton;
    switch (aspiration) {
    case aspiration::kRomance: return kFirst;
    case aspiration::kFamily: return kFirst + 1;
    case aspiration::kFortune: return kFirst + 2;
    case aspiration::kPopularity: return kFirst + 4;
    case aspiration::kKnowledge: return kFirst + 5;
    case aspiration::kPleasure: return kFirst + 7;
    case aspiration::kGrilledCheese: return kFirst + 8;
    default: return 0;
    }
}

} // namespace

cTSWinProcSecondaryAspirationChooser::cTSWinProcSecondaryAspirationChooser(cITSNeighbor *neighbor)
    : mNeighbor(neighbor), mPerson(PersonOfNeighbor(neighbor))
{
}

cTSWinProcSecondaryAspirationChooser::~cTSWinProcSecondaryAspirationChooser() noexcept {}

bool cTSWinProcSecondaryAspirationChooser::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcSecondaryAspirationChooser::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcSecondaryAspirationChooser *>(this);
    AddRef();
    return true;
}

// ---- filling the window ----------------------------------------------------------------------------------------------

bool cTSWinProcSecondaryAspirationChooser::OnGenMessage5(Window *window, WindowMessage *message)
{
    mDialog = window;
    if (mDialog) {
        mDialog->SetFlag(kWinFlagCenter, 1);
        FindControls();
        LoadAspirations();
        if (mPerson) {
            ShowName();
            CreatePortrait();
        }
        CreateWants();
        EnableAspirationButtons();
        if (mAspiration != aspiration::kNone) {
            QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(mTimer.AsPPVoid());
            mPanelLeft.mSteps = 4;
            mPanelLeft.mMinChangeSq = 1.0f;
            mPanelLeft.mMinChange = 1.0f;
            mPanelLeft.Snap(0.0f);
            SelectAspirationButtons();
        }
    }
    if (mAcceptButton) mAcceptButton->GetWindow()->SetFlag(kWinFlagEnabled, mSecondaryAspiration > 0);
    if (mCancelButton) mCancelButton->GetWindow()->SetFlag(kWinFlagEnabled, 1);
    ShowBenefits();
    return cTSWinProcBaseDialog::OnGenMessage5(window, message);
}

void cTSWinProcSecondaryAspirationChooser::FindControls()
{
    mDialog->GetChildInterfaceRecursive(kAcceptId, cIGZWinBtn::kIID, mAcceptButton.AsPPVoid());
    mDialog->GetChildInterfaceRecursive(kCancelId, cIGZWinBtn::kIID, mCancelButton.AsPPVoid());
    mDialog->GetChildInterfaceRecursive(kPanelWindow, ::cIGZWin::kIid, mPanel.AsPPVoid());
    auto *const filter = As<ifaces::cIGZWinMessageFilter>(static_cast<cIGZWinMessageFilter *>(this));
    for (int i = 0; i < kBenefitCount; ++i) {
        mDialog->GetChildInterfaceRecursive(kBenefitButtonIds[i], cIGZWinBtn::kIID, mBenefitButtons[i].AsPPVoid());
        mBenefitButtons[i]->GetWindow()->AddMessageHook(filter);
        mDialog->GetChildInterfaceRecursive(kBenefitIconIds[i], cIGZWinBitmap::kIID, mBenefitIcons[i].AsPPVoid());
    }
}

// The primary aspiration is what is left of the Sim's without the secondary one.
void cTSWinProcSecondaryAspirationChooser::LoadAspirations()
{
    if (!mPerson) {
        mAspiration = aspiration::kNone;
        return;
    }
    mAspiration = static_cast<int16_t>(mPerson->GetPersonData(kDataAspiration, 1));
    mSecondaryAspiration = WantGetSecondaryAspiration(mPerson.Get());
    if (mSecondaryAspiration > 0) mAspiration ^= mSecondaryAspiration;
}

void cTSWinProcSecondaryAspirationChooser::ShowName()
{
    auto *const label = As<Window>(mDialog->GetChildWindowFromIDRecursive(kNameWindow));
    if (!label) return;
    const bool female = mPerson->GetPersonData(kDataGender, 1) == kFemale;
    const cRZString prompt = LoadText(kNamePrompts, female ? 10 : 9);
    cRZString first;
    cRZString last;
    As<cITSObjectSelector>(mNeighbor->GetPersonData())->CopyCatalogName(&first);
    As<cITSObjectSelector>(mNeighbor->GetPersonData())->CopyCatalogDescription(&last);
    const cRZString fullName = *ui_text::JoinFullName(&first, &last);
    cRZString caption;
    caption.Sprintf(prompt.ToChar(), fullName.ToChar());
    label->SetCaption(&caption);
}

void cTSWinProcSecondaryAspirationChooser::CreatePortrait()
{
    mPortrait = new cTSWinProcThumbnail;
    if (!mPortrait->AttachToChild(As<::cIGZWin>(mDialog.Get()), kPortraitWindow)) return;
    mPortrait->SetUseSmallIcon(false);
    mPortrait->SetObjectInfo(As<cITSObjectSelector>(mNeighbor->GetPersonData()));
}

void cTSWinProcSecondaryAspirationChooser::CreateWants()
{
    mWants = new cTSWinProcWantsCatalog;
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (mDialog->GetChildInterfaceRecursive(kWantsWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) {
        cRZAutoRefCount<cIGZWinProc> winProc;
        if (mWants->QueryInterface(cIGZWinProc::kIid, winProc.AsPPVoid())) host->SetWinProc(winProc.Get());
    }
    if (mPanel) mPanelMargin = mPanel->GetHeight() - mWants->GetWindow()->GetBottom();
}

void cTSWinProcSecondaryAspirationChooser::EnableButton(uint32_t id, bool enabled)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (mDialog->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid()))
        button->GetWindow()->SetFlag(kWinFlagEnabled, enabled);
}

void cTSWinProcSecondaryAspirationChooser::EnableAspirationButtons()
{
    const bool bigfoot = mPerson ? IsBigfoot(mPerson.Get()) : IsBigfootNeighbor(mNeighbor.Get());
    EnableButton(ButtonOf(aspiration::kRomance), !bigfoot);
    EnableButton(ButtonOf(aspiration::kFamily), !bigfoot);
    EnableButton(ButtonOf(aspiration::kPleasure), !bigfoot && static_cast<uint8_t>(appinit::IsOptionSet(kOptionNightlife)) != 0);
}

// The primary aspiration cannot be chosen again; the secondary one the Sim has already is on.
void cTSWinProcSecondaryAspirationChooser::SelectAspirationButtons()
{
    if (const uint32_t primary = ButtonOf(mAspiration)) EnableButton(primary, false);
    const uint32_t secondary = ButtonOf(mSecondaryAspiration);
    cRZAutoRefCount<cIGZWinBtn> button;
    if (secondary && mDialog->GetChildInterfaceRecursive(secondary, cIGZWinBtn::kIID, button.AsPPVoid()))
        button->SetOnState(1);
}

// ---- the player's choice ---------------------------------------------------------------------------------------------

bool cTSWinProcSecondaryAspirationChooser::OnCommand(Window *, WindowMessage *message)
{
    return message->param1 == kCommandPickWindow && OnCommandId(message->param2);
}

bool cTSWinProcSecondaryAspirationChooser::OnCommandId(uint32_t id)
{
    if (id == kAcceptId || id == kCancelId) {
        if (id == kAcceptId) OnCommandA();
        else OnCommandB();
        return true;
    }

    constexpr uint32_t kAspirationButtons = 0xcdc0000;
    if ((id & kAspirationButtons) == kAspirationButtons) {
        if (mNeighbor) {
            const int32_t chosen = 1 << ((id - 1) & 31);
            if (chosen == mAspiration || chosen == mSecondaryAspiration) {
                mPanelMove = mPanelMove == kPanelOut ? kPanelIn : kPanelOut;
            } else {
                mSecondaryAspiration = static_cast<int16_t>(chosen);
                mPanelMove = kPanelNewAspiration;
            }
        }
        GZWinEnableOnlyInRange(mDialog.Get(), kFirstAspirationButton, kAspirationButtonCount, id);
    }
    UpdateAcceptButton();
    ShowBenefits();
    return cTSWinProcBaseDialog::OnCommandId(id);
}

bool cTSWinProcSecondaryAspirationChooser::UpdateAcceptButton()
{
    const bool chosen = mSecondaryAspiration != kNotChosen && mSecondaryAspiration != aspiration::kGrowUp;
    if (mAcceptButton) mAcceptButton->GetWindow()->SetFlag(kWinFlagEnabled, chosen);
    if (mCancelButton) mCancelButton->GetWindow()->SetFlag(kWinFlagEnabled, 1);
    return chosen;
}

bool cTSWinProcSecondaryAspirationChooser::OnCommandA()
{
    mPerson->SetPersonData(kDataAspiration, static_cast<uint16_t>(mAspiration | mSecondaryAspiration), 1);
    SetSecondaryAspiration(mPerson.Get(), static_cast<uint16_t>(mSecondaryAspiration));
    return cTSWinProcBaseDialog::OnCommandA();
}

// ---- the aspiration's benefits ---------------------------------------------------------------------------------------

uint16_t cTSWinProcSecondaryAspirationChooser::GetAspirationIndex(uint16_t bits)
{
    uint16_t index = 0;
    if (static_cast<int16_t>(bits) < 0) return index; // -1: none
    for (uint16_t i = 0; i < kAspirationButtonCount; ++i) {
        if (bits & (1 << i)) index = i;
    }
    return index;
}

// The aspiration's number among the benefits' tracks is a constant of their object.
int32_t cTSWinProcSecondaryAspirationChooser::GetBenefitsBefore(cITSObjectSelector *object)
{
    cRZAutoRefCount<cITSBehaviorConstants> tracks;
    object->GetBehavior()->GetConstants(lifetime_benefits::kTrackConstants, cITSBehaviorConstants::kIid,
                                        tracks.AsPPVoid());
    const uint16_t aspiration = GetAspirationIndex(static_cast<uint16_t>(mSecondaryAspiration));
    return tracks->GetConstant(lifetime_benefits::kFirstAspirationTrack + aspiration) * kBenefitsPerAspiration;
}

void cTSWinProcSecondaryAspirationChooser::ShowBenefits()
{
    if (mSecondaryAspiration == kNotChosen) return;
    const cRZAutoRefCount<cITSObjectSelector> object(lifetime_benefits::FindObject());
    if (!object) return;
    const int32_t before = GetBenefitsBefore(object.Get());
    for (int i = 0; i < kBenefitCount; ++i)
        ShowBenefit(mBenefitIcons[i].Get(), static_cast<uint16_t>(before + 1 + i), object.Get());
}

bool cTSWinProcSecondaryAspirationChooser::ShowBenefit(cIGZWinBitmap *icon, uint16_t benefit,
                                                       cITSObjectSelector *object)
{
    using popup_picture::Resize;
    if (!object) return false;
    auto *const window = As<Window>(icon->GetWindow());
    const auto width = static_cast<uint32_t>(window->GetWidth());
    const auto height = static_cast<uint32_t>(window->GetHeight());
    cRZAutoRefCount<cIGZBuffer> image;
    lifetime_benefits::GetImage(object, benefit, cIGZBuffer::kIid, image.AsPPVoid());
    // DEVIATION(ub-fix): 0x7d6cc6 measures the picture without a check, so a benefit without one crashes the game; the
    // icon keeps the last one here.
    if (!image) return false;
    if (image->GetWidth() > width || image->GetHeight() > height) {
        popup_picture::ResizeImage(image, width, height, Resize::kStretch);
    } else if (image->GetWidth() < width) {
        // ORIGINAL-BUG: 0x7d6cef compares the heights the wrong way round (once more for a higher picture), so one that is
        // only too low is shown as it is.
        popup_picture::ResizeImage(image, width, height, Resize::kCrop);
    }
    icon->SetImage(As<cIGZLegacyImage>(image.Get()));
    window->SetVisible(1);
    return true;
}

// Mouse enter and exit of the benefits' buttons.
bool cTSWinProcSecondaryAspirationChooser::FilterMessage(Window *window, WindowMessage *message)
{
    if (message->id != WindowMessage::kMouseEnter && message->id != WindowMessage::kMouseExit) return false;
    if (mSecondaryAspiration < 0) return false;
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!window || !window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) return false;
    if (!mPopup) {
        mPopup = new cTSWinProcLTARewardPopup;
        mPopup->LoadWindow();
    }
    if (message->id == WindowMessage::kMouseExit) {
        mPopup->Hide();
        return false;
    }

    const cRZAutoRefCount<cITSObjectSelector> object(lifetime_benefits::FindObject());
    if (!object) return false;
    const auto benefit =
        static_cast<uint16_t>(GetBenefitsBefore(object.Get()) + BenefitOfButton(window->GetID()));
    cRZString title;
    cRZString description;
    lifetime_benefits::GetTexts(object.Get(), benefit, &title, &description);
    cRZAutoRefCount<cIGZBuffer> image;
    lifetime_benefits::GetImage(object.Get(), benefit, cIGZBuffer::kIid, image.AsPPVoid());
    int32_t avoid[4];
    std::copy_n(window->GetScreenAreaPtr(), std::size(avoid), avoid);
    mPopup->SetContent(image.Get(), &title, &description);
    mPopup->SetAvoidRect(avoid);
    mPopup->SetAvoidPlacement(true, kRightOfAvoidRect);
    mPopup->Show();
    return false;
}

// ---- the sliding panel -----------------------------------------------------------------------------------------------

void cTSWinProcSecondaryAspirationChooser::ShowAspiration()
{
    struct Texts {
        int16_t aspiration;
        uint16_t title;
        uint16_t description;
    };
    static constexpr Texts kTexts[] = {
        {aspiration::kRomance, 0xd, 6},       {aspiration::kFamily, 9, 1},     {aspiration::kFortune, 0xb, 3},
        {aspiration::kPopularity, 0xa, 2},    {aspiration::kKnowledge, 0xc, 4}, {aspiration::kGrowUp, 0xe, 7},
        {aspiration::kPleasure, 0x28, 0x2a}, {aspiration::kGrilledCheese, 0x29, 0x2b},
    };
    if (!mPanel) return;

    cRZString title;
    cRZString description;
    for (const Texts &texts : kTexts) {
        if (texts.aspiration != mSecondaryAspiration) continue;
        title.mString = LoadText(kAspirationTexts, texts.title).mString;
        description.mString = LoadText(kAspirationTexts, texts.description).mString;
    }

    // One under the other: the title, the description, the wants.
    int32_t bottom = 0;
    if (auto *const label = As<Window>(mPanel->GetChildWindowFromIDRecursive(kTitleText))) {
        label->SetCaption(&title);
        bottom = label->GetBottom();
    }
    cRZAutoRefCount<cIGZWinText> text;
    if (mPanel->GetChildInterfaceRecursive(kDescriptionText, cIGZWinText::kIID, text.AsPPVoid())) {
        text->GetWindow()->MoveTo(text->GetWindow()->GetLeft(), bottom);
        text->SetCaption(&description);
        text->SizeToText(false, false);
        bottom = text->GetWindow()->GetBottom();
    }
    if (mWants) {
        mWants->GetWindow()->MoveTo(mWants->GetWindow()->GetLeft(), bottom);
        mWants->ShowAspiration(static_cast<uint32_t>(mSecondaryAspiration));
        bottom = mWants->GetWindow()->GetBottom();
    }

    mPanel->SetHeight(mPanelMargin + bottom);
    if (auto *const background = As<Window>(mPanel->GetChildWindowFromID(kPanelBackground)))
        background->SetHeight(mPanel->GetHeight());
    auto *const parent = As<Window>(mPanel->GetParent());
    int32_t right = mPanel->GetRight();
    bottom = mPanel->GetBottom();
    mPanel->ConvertPointTo(parent, &right, &bottom);
    parent->SetSize(parent->GetWidth(), std::max(bottom, parent->GetHeight()));
}

bool cTSWinProcSecondaryAspirationChooser::OnTick(Window *)
{
    if (!mTimer || !mPanel) return true;
    const uint32_t now = mTimer->GetTime();
    MovePanel(now);
    mLastTick = now;
    if (!TimedOut(now)) return true;
    mShownAt = 0;
    return OnCommandB();
}

void cTSWinProcSecondaryAspirationChooser::MovePanel(uint32_t now)
{
    if (mAspiration != aspiration::kNone) {
        switch (mPanelMove) {
        case kPanelNewAspiration:
            ShowAspiration();
            mPanelMove = kPanelOut;
            break;
        case kPanelIn: mPanelLeft.SetTarget(0.0f); break;
        case kPanelOut: {
            auto *const parent = As<Window>(mPanel->GetParent());
            mPanelLeft.SetTarget(static_cast<float>(parent->GetWidth() - mPanel->GetWidth()));
            break;
        }
        default: break;
        }
    }
    mPanelLeft.Step(now - mLastTick);
    PlacePanel();
}

// The panel where its smoothed left edge is now, the dialog made wide enough to show it.
void cTSWinProcSecondaryAspirationChooser::PlacePanel()
{
    const float left = mPanelLeft.mCurrent;
    const auto panelWidth = static_cast<float>(mPanel->GetWidth());
    cGZRect area{static_cast<int32_t>(left), 0, static_cast<int32_t>(panelWidth + left), mPanel->GetBottom()};
    if (*reinterpret_cast<const cGZRect *>(mPanel->GetAreaPtr()) == area) return;

    mPanel->SetAreaRect(&area.left);
    mPanel->Invalidate();
    int32_t right = mPanel->GetRight();
    int32_t bottom = mPanel->GetBottom();
    mPanel->ConvertPointTo(mDialog.Get(), &right, &bottom);
    const int32_t missing = std::max(right - mDialog->GetRight(), 0);
    mDialog->SetSize(mDialog->GetWidth() + missing, mDialog->GetHeight());
}

// Unattended test runs close the dialog on their own.
bool cTSWinProcSecondaryAspirationChooser::TimedOut(uint32_t now)
{
    if (!TSGlobals()->TestingCheatsEnabled()) return false;
    const cIGZCmdLine *const commandLine = RZFramework()->CommandLine();
    return mShownAt != 0 && commandLine->IsSwitchPresent(cRZString("autoTimeoutDialogs")) &&
           now - mShownAt > mAutoCancelAfter;
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSecondaryAspirationChooserAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnTick(Self *self, void *, Window *window) { return self->Self::OnTick(window); }
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
bool __fastcall Adapters::OnCommandId(Self *self, void *, uint32_t id) { return self->Self::OnCommandId(id); }
bool __fastcall Adapters::OnCommandA(Self *self) { return self->Self::OnCommandA(); }
bool __fastcall Adapters::FilterMessage(cIGZWinMessageFilter *face, void *, Window *window, WindowMessage *message)
{
    return static_cast<Self *>(face)->Self::FilterMessage(window, message);
}
bool __fastcall Adapters::UpdateAcceptButton(Self *self) { return self->UpdateAcceptButton(); }
void __fastcall Adapters::ShowAspiration(Self *self) { self->ShowAspiration(); }
void __fastcall Adapters::ShowBenefits(Self *self) { self->ShowBenefits(); }
uint32_t __fastcall Adapters::GetAspirationIndex(Self *self, void *, uint16_t bits)
{
    return self->GetAspirationIndex(bits);
}
bool __fastcall Adapters::ShowBenefit(Self *self, void *, cIGZWinBitmap *icon, uint16_t benefit,
                                      cITSObjectSelector *object)
{
    return self->ShowBenefit(icon, benefit, object);
}
