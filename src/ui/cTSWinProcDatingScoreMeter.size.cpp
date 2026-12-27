// cTSWinProcDatingScoreMeter (src/ui/cTSWinProcDatingScoreMeter.h). Built /O1 as the game's.
#include "ui/cTSWinProcDatingScoreMeter.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZKeyboard.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSWantSimulator.h"
#include "ui/SimPortrait.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcLivePanel.h"
#include "ui/cTSWinProcPanelWantsAndFears.h"

#include <algorithm>
#include <cmath>

#pragma comment(linker, "/alternatename:_cTSWinProcDatingScoreMeter_Constructor=??0cTSWinProcDatingScoreMeter@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcDatingScoreMeter_Destructor=??1cTSWinProcDatingScoreMeter@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcDatingScoreMeter_vftable=??_7cTSWinProcDatingScoreMeter@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcDatingScoreMeter_face_vftable=??_7cTSWinProcDatingScoreMeter@@6BcITSWinProcDatingScoreMeter@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcDatingScoreMeter_target_vftable=??_7cTSWinProcDatingScoreMeter@@6BcIGZMessageTarget2@@@")

namespace {

constexpr uint32_t kUnknownIid = 1; // cIGZUnknown

using Meter = cTSWinProcDatingScoreMeter;

// Sent to the window by the user interface's bridge.
enum WindowMessageId : uint32_t {
    kMsgPersonSelected = 0x2d1bd953,
    kMsgPersonDataChanged = 0xfabce39a,    // the bridge's kSelectedPersonChanged; the meter reads the person data anew
    kMsgWantSlotCountChanged = 0x8fce6d74, // param1: whose
};
// Sent to the message target.
enum MessageId : uint32_t {
    kMsgModeEntered = 0x8b,
    kMsgModeExited = 0x8c,
    kMsgThumbnailChanged = 0xc7, // data 1: the kind of picture; data 2: whose
};
constexpr uint32_t kSimHeadPicture = 0x6c27daef;

// The meter's controls.
enum Control : uint32_t {
    kRiseAnimation = 0xb,
    kFallAnimation = 0xc,
    kTopAnimation = 0xe,
    kMeterPart = 0xca,
    kMeterPartEmpty = 0xcc,
    kBarPart = 0xda,
    kBarPartEmpty = 0xdc,
    kBarArea = 0x1000,
    kBarHost = 0x2000,
    kRiseImage = 0x2003,
    kFallImage = 0x2004,
    kTopLevelOff = 0x3001, // the lowest level has the highest id
    kTopLevelOn = 0x4001,
    kTime = 0x5000,
    kTimeWarning = 0x5001,
    kPortrait = 0x9000,
    kPortraitMask = 0x9001,
    kPortraitPicture = 0x9002,
    kPortraitButton = 0x900e,
    kAspirations = 0xd000,
    kFirstAspiration = 0xd001,
    kLastAspiration = 0xd007,
    kWantsArea = 0xf000,
    kFewWants = 0xf001,
    kManyWants = 0xf002,
    kFewWantsEmpty = 0xf003,
    kManyWantsEmpty = 0xf004,
    kWantsHost = 0xf0ff,
};
// By Kind.
constexpr uint32_t kWindowIds[] = {0x0f8760d3, 0x8fc81054};
constexpr uint32_t kScripts[] = {0xcafe0065, 0xcafe0070};
constexpr uint32_t kTuningObjects[] = {0x4f7ab31a, 0x8f277757}; // the objects whose constants tune the score

constexpr uint32_t kWantsScript = 0x49064900; // and the id of its window
constexpr uint32_t kWantsPanelClass = 0x4d8fb500;
constexpr uint32_t kPanelAtTheTop = 0x30899910; // a window of the toolbar; the meter goes below it

// The aspirations with a mark among the controls kFirstAspiration to kLastAspiration, in their order.
constexpr uint16_t kAspirationMarks[] = {0x2, 0x4, 0x10, 0x20, 0x1, 0x80, 0x100};

// Person data
constexpr uint32_t kPrimaryAspiration = 0x2e;
constexpr uint32_t kDateMinutesLeft = 0xbd;
constexpr uint32_t kDateScore = 0xbe;
constexpr uint32_t kDatePartner = 0xc2; // a neighbour id; 0 on a group outing

constexpr uint32_t kScoreConstants = 0x100d; // the scores at which the levels end
constexpr uint32_t kDateConstants = 0x1001;
constexpr int32_t kWarningMinutesConstant = 12;

constexpr int32_t kMargin = 20; // of the window to the right and the top
constexpr int32_t kBarMax = 1000;
constexpr int32_t kTopLevel = Meter::kLevelCount - 1;
constexpr uint32_t kMostFewWants = 4;
constexpr uint32_t kForever = 100000; // loops
constexpr int32_t kBlinkTicks = 30;
constexpr uint32_t kKeyControl = 0x11;

void ShowWindow(const cRZAutoRefCount<cIGZWin> &window, bool shown)
{
    if (!window) return;
    if (shown) window->SetVisible(1);
    else window->Hide();
}
void ShowText(const cRZAutoRefCount<cIGZWinText> &text, bool shown)
{
    if (!text) return;
    if (shown) text->GetWindow()->SetVisible(1);
    else text->GetWindow()->Hide();
}

template <class T> void FindDescendant(cIGZWin *window, uint32_t id, uint32_t iid, cRZAutoRefCount<T> &out)
{
    window->GetChildInterfaceRecursive(id, iid, out.AsPPVoid());
}

void PlayUISound(uint32_t key)
{
    constexpr uint32_t kPlayEvent = 1;
    if (auto *const sound = static_cast<cIGZSndSys *>(GetCachedSoundProbe())) sound->PostEvent(kPlayEvent, key, 0, 0, 0);
}

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cITSPerson *SelectedPerson()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const bridge = globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
    return bridge ? bridge->GetSelectedPerson() : nullptr;
}

cITSNeighbor *FindNeighbor(uint16_t neighborId)
{
    auto *const neighbors = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    return static_cast<cITSNeighbor *>(neighbors->GetNeighbor(static_cast<int16_t>(neighborId), 1));
}

int16_t PersonData(cITSPerson *person, uint32_t index) { return static_cast<int16_t>(person->GetPersonData(index, 1)); }

// The aspiration whose mark the meter shows for a neighbour: the secondary one of those who have two.
uint16_t AspirationOf(cITSNeighbor *neighbor)
{
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    auto *const person =
        objects ? static_cast<cITSPerson *>(objects->FindObjectByHandle(neighbor->GetPersonDataId())) : nullptr;
    if (!person) return neighbor->GetAttribute(kPrimaryAspiration);
    const int16_t aspirations = PersonData(person, kPrimaryAspiration); // the flags of both
    const int16_t secondary = WantGetSecondaryAspiration(As<ifaces::cITSPerson>(person));
    return static_cast<uint16_t>(secondary > 0 ? aspirations ^ secondary : aspirations);
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cITSWinProcDatingScoreMeter *__cdecl cTSWinProcDatingScoreMeter::Create() { return new cTSWinProcDatingScoreMeter; }

cTSWinProcDatingScoreMeter::cTSWinProcDatingScoreMeter()
{
    for (const uint32_t id : {kMsgPersonSelected, kMsgPersonDataChanged, kMsgWantSlotCountChanged})
        mWindowMessages.mIds.insert(id);
    for (const uint32_t id : {kMsgModeEntered, kMsgModeExited, kMsgThumbnailChanged}) mMessageIds.insert(id);
    mScoreCurve = std::make_unique<cTSPiecewiseFunction>();
    mScoreCurve->Clear();
    mScoreCurve->Reset(kLevelCount + 1);
}

// DEVIATION(leak-fix): 0x62aef8 frees the score curve without its destructor, which leaves its points behind.
cTSWinProcDatingScoreMeter::~cTSWinProcDatingScoreMeter() noexcept {}

bool cTSWinProcDatingScoreMeter::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kUnknownIid || riid == cITSWinProcDatingScoreMeter::kIid) {
        *ppv = static_cast<cITSWinProcDatingScoreMeter *>(this);
    } else if (riid == cIGZWinProc::kIid) {
        *ppv = static_cast<cIGZWinProc *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcDatingScoreMeter::LoadWindow(Kind kind)
{
    mKind = kind;
    cITSMainToolbar *const toolbar = Toolbar();
    cIGZUnknown *const lotView = toolbar ? toolbar->GetSceneGraphWindow() : nullptr;
    if (!lotView) return false;
    mScript = kScripts[mKind != kDate];
    return LoadUIScript(mScript, lotView, this, nullptr, true);
}

bool cTSWinProcDatingScoreMeter::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;

    mWindow->SetID(kWindowIds[mKind != kDate]);
    mWindow->SetFlag(cGZWin::kFlagTimerWindow, 1);
    mWindow->Hide();
    mTop = kMargin;
    mRightMargin = mWindow->GetWidth() + kMargin;

    FindDescendant(mWindow.Get(), kMeterPart, cIGZWin::kIid, mMeterPart);
    FindDescendant(mWindow.Get(), kMeterPartEmpty, cIGZWin::kIid, mMeterPartEmpty);
    cRZAutoRefCount<cIGZWin> barArea;
    if (mWindow->GetChildInterface(kBarArea, cIGZWin::kIid, barArea.AsPPVoid())) AttachBar(barArea.Get());
    for (int32_t level = 0; level < kLevelCount; ++level)
        FindDescendant(mWindow.Get(), kTopLevelOff + kTopLevel - level, cIGZWin::kIid, mLevelOff[level]);
    for (int32_t level = 0; level < kLevelCount; ++level)
        FindDescendant(mWindow.Get(), kTopLevelOn + kTopLevel - level, cIGZWin::kIid, mLevelOn[level]);

    mWindow->GetChildInterface(kTime, cIGZWinText::kIID, mTime.AsPPVoid());
    mWindow->GetChildInterface(kTimeWarning, cIGZWinText::kIID, mTimeWarning.AsPPVoid());
    ShowText(mTime, true);
    ShowText(mTimeWarning, false);
    LoadTuning();

    mWindow->GetChildInterface(kWantsArea, cIGZWin::kIid, mWantsArea.AsPPVoid());
    if (mWantsArea) AttachWants();
    return true;
}

// The bar and the pictures around it, which are all in the window `area`.
void cTSWinProcDatingScoreMeter::AttachBar(cIGZWin *area)
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (area->GetChildInterface(kBarHost, cIGZWinGen::kIID, host.AsPPVoid()) &&
        static_cast<uint8_t>(
            GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cITSWinProcFillBar::kIid, mBar.AsPPVoid()))) {
        mBar->SetOrientation(0);
        mBar->SetEditable(false);
        mBar->SetMin(0);
        mBar->SetMax(kBarMax);
        host->SetWinProc(mBar->AsWinProc());
    }
    FindDescendant(area, kRiseAnimation, cITSWinAnimatedBMP::kIid, mRiseAnimation);
    FindDescendant(area, kFallAnimation, cITSWinAnimatedBMP::kIid, mFallAnimation);
    FindDescendant(area, kTopAnimation, cITSWinAnimatedBMP::kIid, mTopAnimation);
    FindDescendant(area, kBarPart, cIGZWin::kIid, mBarPart);
    FindDescendant(area, kBarPartEmpty, cIGZWin::kIid, mBarPartEmpty);
    FindDescendant(area, kRiseImage, cITSWinAnimatedBMP::kIid, mRiseImage);
    FindDescendant(area, kFallImage, cITSWinAnimatedBMP::kIid, mFallImage);
}

// The part that opens with the partner's wants and fears, and the panel in it.
void cTSWinProcDatingScoreMeter::AttachWants()
{
    mWantsArea->GetChildInterface(kFewWants, cIGZWin::kIid, mFewWants.AsPPVoid());
    mWantsArea->GetChildInterface(kManyWants, cIGZWin::kIid, mManyWants.AsPPVoid());
    mWantsArea->GetChildInterface(kFewWantsEmpty, cIGZWin::kIid, mFewWantsEmpty.AsPPVoid());
    mWantsArea->GetChildInterface(kManyWantsEmpty, cIGZWin::kIid, mManyWantsEmpty.AsPPVoid());
    if (!mWantsArea->GetChildInterface(kWantsHost, cIGZWin::kIid, mWantsHost.AsPPVoid())) return;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(kWantsPanelClass, cIGZWinProc::kIid, mWantsPanel.AsPPVoid()))) return;
    if (!LoadUIScript(kWantsScript, mWantsHost.Get(), mWantsPanel.Get(), nullptr, true)) return;

    ifaces::cIGZWin *const panelWindow = mWantsHost->GetChildWindowFromID(kWantsScript);
    if (panelWindow && panelWindow->QueryInterface(cIGZWinGen::kIID, mWantsWindow.AsPPVoid()))
        mWantsWindow->GetWindow()->MoveTo(0, 0);
    cRZAutoRefCount<cITSWinProcPanelWantsAndFears> wants;
    if (mWantsPanel->QueryInterface(cITSWinProcPanelWantsAndFears::kIid, wants.AsPPVoid())) {
        wants->SetPopupBesidePanel(false);
        wants->SetPopupForOuting(true);
        wants->SetScoreIsEmpty(false);
    }
}

bool cTSWinProcDatingScoreMeter::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    mWindow = nullptr;
    mShown = false;
    mBar = nullptr;
    mTime = nullptr;
    mTimeWarning = nullptr;
    mRiseAnimation = nullptr;
    mFallAnimation = nullptr;
    mTopAnimation = nullptr;
    mMeterPart = nullptr;
    mMeterPartEmpty = nullptr;
    mBarPart = nullptr;
    mBarPartEmpty = nullptr;
    mRiseImage = nullptr;
    mFallImage = nullptr;
    for (int32_t level = 0; level < kLevelCount; ++level) {
        mLevelOff[level] = nullptr;
        mLevelOn[level] = nullptr;
    }
    mWantsArea = nullptr;
    mWantsWindow = nullptr;
    mWantsPanel = nullptr;
    mFewWants = nullptr;
    mManyWants = nullptr;
    mFewWantsEmpty = nullptr;
    mManyWantsEmpty = nullptr;
    mHasFewWants = false;
    mWantsHost = nullptr;
    return cRZWinProc4::OnGenMessage6(window, message);
}

void cTSWinProcDatingScoreMeter::UpdatePosition()
{
    auto *const manager = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD());
    auto *const main = static_cast<ifaces::cIGZWin *>(manager->GetMainWindow());
    if (!main || !mWindow) return;
    const int32_t left = main->GetWidth() - mRightMargin;
    int32_t top = mTop;
    auto *const panel = As<cIGZWin>(Toolbar()->GetControlPanelWindow(kPanelAtTheTop));
    if (panel && panel->IsVisible()) top += panel->GetBottom();
    if (left != mWindow->GetLeft() || top != mWindow->GetTop()) mWindow->MoveTo(left, top);
}

void cTSWinProcDatingScoreMeter::SetAllowed(bool allowed)
{
    mAllowed = allowed;
    SetShown(mShown, true);
}

void cTSWinProcDatingScoreMeter::SetShown(bool shown, bool force)
{
    if (mShown == shown && !force) return;
    mShown = shown;
    ShowWindow(mWindow, mShown && mModeEntered && mAllowed);
}

// ---- messages --------------------------------------------------------------------------------------------------------

bool cTSWinProcDatingScoreMeter::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->id) {
    case kMsgPersonSelected:
    case kMsgPersonDataChanged:
        Refresh();
        break;
    case kMsgWantSlotCountChanged:
        if (mPartnerId != 0 && message->param1 == static_cast<int16_t>(mPartnerId)) SetExpanded(mExpanded, true, true);
        break;
    default:
        break;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcDatingScoreMeter::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!As<cIGZUnknown>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgModeEntered:
        mModeEntered = true;
        SetShown(mShown, true);
        return true;
    case kMsgModeExited:
        mModeEntered = false;
        SetShown(mShown, true);
        return true;
    case kMsgThumbnailChanged:
        if (standard->GetData1() != kSimHeadPicture || standard->GetData2() != mPartnerDataId) return false;
        SetPartner(mPartnerDataId, mPartnerId, mPartnerAspiration, true);
        return true;
    default:
        return false;
    }
}

bool cTSWinProcDatingScoreMeter::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    constexpr int32_t kButtonClicked = 0x287259f6;
    return message->param1 == kButtonClicked ? OnButtonClick(window, message) : cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcDatingScoreMeter::OnButtonClick(ifaces::cIGZWin *, WindowMessage *message)
{
    const auto button = static_cast<uint32_t>(message->param2);
    if (button < kFirstAspiration || button > kLastAspiration) return false;
    if (cRZKeyboard::AsyncKeyDown(kKeyControl) && TSGlobals()->TestingCheatsEnabled()) {
        cITSWantSimulator *const wants = mPartnerId != 0 ? TSGlobals()->GetWantFearService() : nullptr;
        if (wants) wants->QueueSimUpdate(static_cast<int16_t>(mPartnerId), 0);
        return true;
    }
    SetExpanded(!mExpanded, false, true);
    mPlayerExpanded = mExpanded;
    return true;
}

bool cTSWinProcDatingScoreMeter::OnTick(ifaces::cIGZWin *)
{
    const bool isShown = mWindow && mShown;
    if (isShown && mTimeIsShort) {
        Blink();
    } else {
        ShowText(mTime, true);
        ShowText(mTimeWarning, false);
    }
    if (isShown && mWantsPanel) AnimateWants();
    return true;
}

void cTSWinProcDatingScoreMeter::Blink()
{
    if (++mTicks % kBlinkTicks != 0) return;
    const bool showsWarning = (mTicks / kBlinkTicks) & 1;
    ShowText(mTime, !showsWarning);
    ShowText(mTimeWarning, showsWarning);
}

// ---- the date --------------------------------------------------------------------------------------------------------

void cTSWinProcDatingScoreMeter::Refresh()
{
    if (!mWindow) return;
    const cRZAutoRefCount<cITSPerson> person(SelectedPerson());
    if (!person) {
        mPersonObjectId = 0xffff;
        mLevel = kNoLevel;
        SetShown(false, false);
        return;
    }
    bool atOnce = false;
    if (const uint16_t objectId = person->GetSimObject()->GetObjectId(); objectId != mPersonObjectId) {
        mPersonObjectId = objectId;
        mLevel = kNoLevel;
        atOnce = true;
    }
    if (PersonData(person.Get(), kDateMinutesLeft) <= 0) {
        SetShown(false, atOnce);
        mPersonObjectId = 0xffff;
        SetPartner(0, 0, 0, false);
        return;
    }

    if (!mShown) {
        mLevel = kNoLevel;
        atOnce = true;
    }
    UpdatePosition();
    const int32_t score = PersonData(person.Get(), kDateScore);
    const int32_t minutes = PersonData(person.Get(), kDateMinutesLeft);
    const auto partnerId = static_cast<uint16_t>(PersonData(person.Get(), kDatePartner));
    // A date has a partner and an outing none; the meter of the other kind hides.
    if ((partnerId == 0) != (mKind == kGroupOuting)) {
        SetShown(false, false);
        return;
    }
    cITSNeighbor *const partner = partnerId != 0 ? FindNeighbor(partnerId) : nullptr;
    if (partner && partner->GetPersonData())
        SetPartner(partner->GetPersonDataId(), partner->GetId(), AspirationOf(partner), false);
    else
        SetPartner(0, 0, 0, false);

    const auto points = static_cast<float>(score);
    SetScore(mScoreCurve ? mScoreCurve->Evaluate(points) : points / kBarMax, atOnce);
    SetTimeLeft(minutes, atOnce);
    SetShown(true, atOnce);
}

void cTSWinProcDatingScoreMeter::SetPartner(uint32_t personDataId, uint16_t neighborId, uint16_t aspiration, bool force)
{
    if (mPartnerDataId == personDataId && mPartnerId == neighborId && mPartnerAspiration == aspiration && !force) return;
    mPartnerDataId = personDataId;
    mPartnerId = neighborId;
    mPartnerAspiration = aspiration;

    if (mWantsPanel) {
        cRZAutoRefCount<cITSWinProcPanelWantsAndFears> wants;
        if (mWantsPanel->QueryInterface(cITSWinProcPanelWantsAndFears::kIid, wants.AsPPVoid())) {
            wants->SetNeighbor(static_cast<int16_t>(mPartnerId));
            if (mExpanded) wants->GetSubPanel()->UnidentifiedPanel4();
        }
    }

    auto *const window = As<ifaces::cIGZWin>(mWindow.Get());
    if (mPartnerDataId == 0) {
        if (mExpanded) SetExpanded(false, true, false);
        SetChildFlagNotify(window, kAspirations, 0, 0);
    } else {
        SetExpanded(mPlayerExpanded, true, false);
        SetChildFlagNotify(window, kAspirations, 1, 0);
        uint32_t mark = kFirstAspiration;
        for (const uint16_t marked : kAspirationMarks) SetChildFlagNotify(window, mark++, aspiration == marked, 0);
        for (mark = kFirstAspiration; mark <= kLastAspiration; ++mark) FindChildAndSetEnabled(window, mark, mExpanded);
    }
    ShowPartner();
}

// The partner's name and portrait; without a partner the frame stays hidden.
void cTSWinProcDatingScoreMeter::ShowPartner()
{
    cRZAutoRefCount<cIGZWin> frame;
    if (!mWindow->GetChildInterface(kPortrait, cIGZWin::kIid, frame.AsPPVoid())) return;
    frame->Hide();
    cRZAutoRefCount<cIGZWinBtn> button;
    if (frame->GetChildInterface(kPortraitButton, cIGZWinBtn::kIID, button.AsPPVoid())) {
        cRZString name;
        cITSNeighbor *const partner = mPartnerId != 0 ? FindNeighbor(mPartnerId) : nullptr;
        if (partner) partner->BuildDisplayName(&name);
        button->SetTooltip(&name);
    }
    if (mPartnerDataId == 0) return;

    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!frame->GetChildInterface(kPortraitMask, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    if (!picture->GetImage(cIGZBuffer::kIid, mask.AsPPVoid())) return;
    if (!frame->GetChildInterface(kPortraitPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    const cRZAutoRefCount<cIGZBuffer> portrait = LoadSimPortrait(mPartnerDataId, mask->GetWidth(), mask->GetHeight());
    if (!portrait) return;
    ui_image::ApplyAlphaMask(mask.Get(), portrait.Get());
    picture->SetImage(As<cIGZLegacyImage>(portrait.Get()));
    frame->Invalidate();
    frame->SetVisible(1);
}

void cTSWinProcDatingScoreMeter::SetTimeLeft(int32_t minutes, bool)
{
    constexpr int32_t kMinutesPerHour = 60;
    cRZString text;
    text.Sprintf("%.2u:%.2u", minutes / kMinutesPerHour, minutes % kMinutesPerHour);
    if (mTime) mTime->SetCaption(&text);
    if (mTimeWarning) mTimeWarning->SetCaption(&text);
    mTimeIsShort = minutes <= mWarningMinutes;
}

void cTSWinProcDatingScoreMeter::LoadTuning()
{
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectDefTable *const definitions = globals ? globals->GetObjectDefTable() : nullptr;
    if (!definitions) return;
    auto *const tuning = static_cast<cITSObjectSelector *>(definitions->FindRecord(kTuningObjects[mKind != kDate]));
    if (!tuning || !mScoreCurve) return;

    cRZAutoRefCount<cITSBehaviorConstants> scores;
    if (static_cast<uint8_t>(
            tuning->GetBehavior()->GetConstants(kScoreConstants, cITSBehaviorConstants::kIid, scores.AsPPVoid()))) {
        mUnidentifiedC4 = scores->GetConstant(10);
        mScoreCurve->Clear();
        mScoreCurve->Reset(kLevelCount + 1);
        cTSPiecewiseFunction::Point point{0, 0};
        mScoreCurve->AddPoint(&point);
        for (int32_t level = 0; level < kLevelCount; ++level) {
            point.x = scores->GetConstant(level);
            point.y += 1.0f / kLevelCount;
            mScoreCurve->AddPoint(&point);
        }
    }
    cRZAutoRefCount<cITSBehaviorConstants> date;
    if (static_cast<uint8_t>(
            tuning->GetBehavior()->GetConstants(kDateConstants, cITSBehaviorConstants::kIid, date.AsPPVoid())))
        mWarningMinutes = date->GetConstant(kWarningMinutesConstant);
}

// ---- the score -------------------------------------------------------------------------------------------------------

void cTSWinProcDatingScoreMeter::SetScore(float fraction, bool atOnce)
{
    if (mBar) {
        const auto value = static_cast<int32_t>(fraction * kBarMax);
        if (!atOnce) {
            cRZAutoRefCount<cIGZBuffer> image;
            const auto &source = value >= mBar->GetValue() ? mRiseImage : mFallImage;
            if (source) source->GetBitmapFace()->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
            mBar->SetFilledImage(image.Get());
            mBar->CopyFilledImage();
        }
        mBar->SetValue(value, false, !atOnce);
    }

    constexpr float kLevelStart = 0.0005f; // a level begins just above the score that ends the one before
    int32_t level = 0;
    if (fraction > 0)
        level = std::clamp(static_cast<int32_t>(std::floor((fraction - kLevelStart) * kLevelCount)), 0, kTopLevel);
    if (level == mLevel) return;
    for (int32_t i = 0; i < kLevelCount; ++i) {
        ShowWindow(mLevelOff[i], i != level);
        ShowWindow(mLevelOn[i], i == level);
    }
    if (atOnce) ShowLevelAtOnce(level);
    else PlayLevelChange(level);
    mLevel = level;
}

void cTSWinProcDatingScoreMeter::PlayLevelChange(int32_t level)
{
    if (level > mLevel) {
        PlayUISound(ts2_rva_10de660);
        if (level != kTopLevel) {
            if (mRiseAnimation) mRiseAnimation->Start();
        } else if (mTopAnimation) {
            mTopAnimation->SetLoopCount(kForever);
            mTopAnimation->Start();
        }
    } else {
        PlayUISound(ts2_rva_10de65c);
        if (mTopAnimation && mTopAnimation->IsRunning()) mTopAnimation->SetLoopCount(1); // to its end
        if (mFallAnimation) mFallAnimation->Start();
    }
    const bool isEmpty = level == 0;
    if (isEmpty == mScoreIsEmpty) return;
    mScoreIsEmpty = isEmpty;
    UpdateFrames(true, true, true);
}

void cTSWinProcDatingScoreMeter::ShowLevelAtOnce(int32_t level)
{
    if (mRiseAnimation) mRiseAnimation->Stop();
    if (mFallAnimation) mFallAnimation->Stop();
    if (mTopAnimation) {
        if (level == kTopLevel) {
            mTopAnimation->SetLoopCount(kForever);
            mTopAnimation->Start();
        } else {
            mTopAnimation->Stop();
        }
    }
    mScoreIsEmpty = level == 0;
    UpdateFrames(false, true, true);
}

void cTSWinProcDatingScoreMeter::UpdateFrames(bool fade, bool ofMeter, bool ofWants)
{
    const auto show = [fade](const cRZAutoRefCount<cIGZWin> &window, bool shown) {
        if (window) window->SetFlag(cGZWin::kFlagFades, fade);
        ShowWindow(window, shown);
    };
    if (ofMeter) {
        show(mMeterPart, !mScoreIsEmpty);
        show(mMeterPartEmpty, mScoreIsEmpty);
        show(mBarPart, !mScoreIsEmpty);
        show(mBarPartEmpty, mScoreIsEmpty);
    }
    if (ofWants) {
        const bool showsFew = mExpanded && mHasFewWants;
        const bool showsMany = mExpanded && !mHasFewWants;
        show(mFewWants, showsFew && !mScoreIsEmpty);
        show(mManyWants, showsMany && !mScoreIsEmpty);
        show(mFewWantsEmpty, showsFew && mScoreIsEmpty);
        show(mManyWantsEmpty, showsMany && mScoreIsEmpty);
    }
    if (!mWantsPanel) return;
    cRZAutoRefCount<cITSWinProcPanelWantsAndFears> wants;
    if (mWantsPanel->QueryInterface(cITSWinProcPanelWantsAndFears::kIid, wants.AsPPVoid()))
        wants->SetScoreIsEmpty(mScoreIsEmpty);
}

// ---- the partner's wants ---------------------------------------------------------------------------------------------

void cTSWinProcDatingScoreMeter::SetExpanded(bool expanded, bool force, bool fade)
{
    if (!mWantsArea || (!force && mExpanded == expanded)) return;
    mWantsArea->SetVisible(1);
    // ORIGINAL-BUG: the wants that stay closed for another partner sound as if they opened (0x62ba4d)
    if (!mExpanded) PlayUISound(ts2_rva_10de568);
    else if (!expanded) PlayUISound(ts2_rva_10de56c);
    mExpanded = expanded;

    cITSWantSimulator *const simulator = TSGlobals()->GetWantFearService();
    mHasFewWants = true;
    if (simulator && mPartnerId != 0) {
        int32_t slots = 0;
        if (simulator->Counts(mPartnerId, &slots, nullptr)) mHasFewWants = static_cast<uint32_t>(slots) <= kMostFewWants;
    }
    UpdateFrames(fade, false, true);
    ShowWindow(mWantsHost, mExpanded);
    if (!mWantsPanel || !mExpanded) return;
    cRZAutoRefCount<cITSWinProcUCPSubPanel> panel;
    if (mWantsPanel->QueryInterface(cITSWinProcUCPSubPanel::kIID, panel.AsPPVoid())) panel->UnidentifiedPanel4();
}

void cTSWinProcDatingScoreMeter::AnimateWants()
{
    if (!mExpanded || !mWantsPanel) return;
    cRZAutoRefCount<cITSWinProcPanelWantsAndFears> wants;
    if (mWantsPanel->QueryInterface(cITSWinProcPanelWantsAndFears::kIid, wants.AsPPVoid()))
        wants->Animate(true, !mHasFewWants);
}

// ---- the game's slot RVAs --------------------------------------------------------------------------------------------

using Adapters = cTSWinProcDatingScoreMeterAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcDatingScoreMeter *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcDatingScoreMeter::~cTSWinProcDatingScoreMeter();
    if (flags & 1) ::operator delete(self, sizeof(Self));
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
bool __fastcall Adapters::OnTick(Self *self, void *, ifaces::cIGZWin *window) { return self->Self::OnTick(window); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::LoadWindow(Face *face, void *, Face::Kind kind)
{
    return static_cast<Self *>(face)->Self::LoadWindow(kind);
}
void __fastcall Adapters::UpdatePosition(Face *face) { static_cast<Self *>(face)->Self::UpdatePosition(); }
void __fastcall Adapters::SetAllowed(Face *face, void *, bool allowed)
{
    static_cast<Self *>(face)->Self::SetAllowed(allowed);
}
void __fastcall Adapters::SetShown(Face *face, void *, bool shown, bool force)
{
    static_cast<Self *>(face)->Self::SetShown(shown, force);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
