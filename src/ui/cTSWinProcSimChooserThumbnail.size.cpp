// cTSWinProcSimChooserThumbnail (src/ui/cTSWinProcSimChooserThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcSimChooserThumbnail.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectDefTable.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSMotives.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSWantSimulator.h"
#include "ui/NeighborLookup.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandManager.h" // IsWindowVisibleInHierarchy
#include "ui/cTSUIPaintingService.h" // LoadUIImageResource

#include <algorithm>
#include <cmath>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimChooserThumbnail_vftable=??_7cTSWinProcSimChooserThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimChooserThumbnail_face_vftable=??_7cTSWinProcSimChooserThumbnail@@6BcITSWinProcSimChooserThumbnail@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimChooserThumbnail_msg_vftable=??_7cTSWinProcSimChooserThumbnail@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSimChooserThumbnail_Constructor=??0cTSWinProcSimChooserThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSimChooserThumbnail_Destructor=??1cTSWinProcSimChooserThumbnail@@UAE@XZ")

using Window = ifaces::cIGZWin;
using vacation_ui::TableText;

namespace {

// What a button of the window sends it; param2 is the button.
constexpr uint32_t kCommandButtonClick = 0x287259f6;
constexpr uint32_t kCommandButtonRightClick = 0x287259f0;

// The thumbnail's windows.
constexpr uint32_t kPicture = 0x1000;
constexpr uint32_t kSimButton = 0x2000;
constexpr uint32_t kAwaySimButton = 0x3000;
constexpr uint32_t kFollowedPicture = 0x4000;
constexpr uint32_t kPlatinumBackground = 0x9000;
// The icons that say why the Sim is away.
constexpr uint32_t kAtWorkIcon = 0x5000;
constexpr uint32_t kAtSchoolIcon = 0x6000;
constexpr uint32_t kRanAwayIcon = 0x7000;
constexpr uint32_t kSnuckOutIcon = 0x8000;
constexpr uint32_t kOnTourIcon = 0x900a;
constexpr uint32_t kPetCoolingDownIcon = 0xa000;
constexpr uint32_t kOnJogIcon = 0xa00a;
constexpr uint32_t kOnHikeIcon = 0xb00a;
constexpr uint32_t kAtWorkForcedIcon = 0xc00a; // at work, for a Sim whose autonomy is forced
constexpr uint32_t kBanishedIcon = 0xd00a;
constexpr uint32_t kOnErrandsIcon = 0xd00b;

constexpr uint32_t kMoodImage = 0xe9100002, kImageGroup = 0x499db772;
constexpr uint32_t kMoodMotive = 3;
constexpr int16_t kMoodLimit = 100; // the mood is from -100 to 100
constexpr uint32_t kReadLock = 0x800;

constexpr int32_t kPlatinumScore = 75;
constexpr uint32_t kPlatinumFadeTime = 1500; // ms

constexpr uint32_t kPersonDataFlag = 1; // GetPersonData's second argument, always 1
enum PersonData : uint32_t {
    kPersonDataNeighborId = 0x1f,
    kPersonDataAway = 0x34,
    kPersonDataFlags = 0x54,
    kPersonDataPersonFlags = 0x9f,    // the engine's "Person Flags"; 0x6302c5 reads and clears kRefreshStatus
};
constexpr uint32_t kPetRanAway = 0x80;   // of kPersonDataFlags
constexpr uint32_t kRefreshStatus = 0x4; // of kPersonDataPersonFlags: cleared once the status is up to date

// The string tables.
constexpr uint32_t kLiveTexts = 0x7f96c284;
constexpr uint16_t kAwayTexts = 0x89;
constexpr uint16_t kUniversityTexts = 0xc8;
constexpr uint16_t kAtClassText = 0x1b;
struct AwayText {
    uint32_t mAway;
    uint16_t mEntry; // of kAwayTexts
};
constexpr AwayText kReasons[] = {
    {cTSWinProcSimChooserThumbnail::kAtSchool, 0x1f}, {cTSWinProcSimChooserThumbnail::kAtWork, 0x20},
    {cTSWinProcSimChooserThumbnail::kRanAway, 0x21},  {cTSWinProcSimChooserThumbnail::kSnuckOut, 0x22},
    {cTSWinProcSimChooserThumbnail::kOnTour, 0x23},   {cTSWinProcSimChooserThumbnail::kOnHike, 0x24},
    {cTSWinProcSimChooserThumbnail::kOnJog, 0x25},    {cTSWinProcSimChooserThumbnail::kBanished, 0x26},
    {cTSWinProcSimChooserThumbnail::kOnErrands, 0x27},
};

// What lasts for some hours is a token in the Sim's inventory, and its texts belong to the object that hands it out: in
// table kEffectTexts, the effect ("\nName (") and how many hours of it are left.
constexpr uint16_t kEffectTexts = 0x95;
constexpr int16_t kAnyCategory = -1;

constexpr uint32_t kVacationBenefitsObject = 0x534cb40b;
constexpr uint32_t kVacationToken = 0x334f2151; // its properties: which benefit, and the minutes left of it
constexpr int16_t kTimedBenefitCount = 8;       // the first benefits, whose texts are entries 1 to 8, end after some time
constexpr int32_t kMinutesPerHour = 60;

constexpr uint32_t kWitchControllerObject = 0xb4b33ab5;
constexpr uint32_t kNicenessToken = 0xb4c9b749; // a niceness potion's
enum NicenessProperty { kNicenessAmount = 0, kNicenessEndDay = 1, kNicenessEndHour = 2 };
constexpr uint16_t kNiceText = 1, kMeanText = 2;
enum SimulatorGlobal { kHour = 0, kDay = 1 };
constexpr int32_t kHoursPerDay = 24;

struct HoursLeftTexts {
    uint16_t mSeveral; // after the number
    uint16_t mLessThanOne;
    uint16_t mOne;
};
constexpr HoursLeftTexts kVacationHours = {9, 10, 11};
constexpr HoursLeftTexts kNicenessHours = {3, 4, 5};

void AppendHoursLeft(cRZString &text, int32_t hours, const HoursLeftTexts &entries, uint32_t group)
{
    if (hours > 1) {
        cRZString number;
        number.Sprintf("%d", hours);
        text += number.ToChar();
        text += " ";
        text += TableText(kEffectTexts, entries.mSeveral, group).ToChar();
    } else {
        text += TableText(kEffectTexts, hours == 1 ? entries.mOne : entries.mLessThanOne, group).ToChar();
    }
}

cITSMainToolbar *MainToolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cITSUIBridge *UIBridge()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
}

cITSObjectSelector *FindObjectInfo(uint32_t guid)
{
    return static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
}

bool IsSimButton(uint32_t id) { return id == kSimButton || id == kAwaySimButton; }

} // namespace

cTSWinProcSimChooserThumbnail::cTSWinProcSimChooserThumbnail()
{
    mWindowMessages.mIds.insert(kUpdateMoodMessage);
    mMessageIds.insert(kMsgAspirationChanged);
}

cTSWinProcSimChooserThumbnail::~cTSWinProcSimChooserThumbnail() noexcept {}

cITSWinProcSimChooserThumbnail *__cdecl cTSWinProcSimChooserThumbnail::Create()
{
    return new (std::nothrow) cTSWinProcSimChooserThumbnail;
}

bool cTSWinProcSimChooserThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == kMessageTarget2Iid) {
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
    } else if (riid == cITSWinProcSimChooserThumbnail::kIid) {
        *ppv = static_cast<cITSWinProcSimChooserThumbnail *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- The window -----------------------------------------------------------------------------------------------------

bool cTSWinProcSimChooserThumbnail::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id != kUpdateMoodMessage) return cRZWinProc4::DoWinProcMessage(window, message);
    if (IsWindowVisibleInHierarchy(As<::cIGZWin>(mWindow.Get()))) UpdateMood();
    return true;
}

bool cTSWinProcSimChooserThumbnail::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    mWindow = window;
    if (!mWindow) return false;

    mWindow->SetFlag(cGZWin::kFlagTimerWindow, true);
    ui_image::LoadUIImageResource(kMoodImage, cIGZBuffer::kIid, mMoodColors.AsPPVoid(), kImageGroup);
    mWindow->GetChildInterfaceRecursive(kSimButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kAwaySimButton, cIGZWinBtn::kIID, mAwayButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kFollowedPicture, ::cIGZWin::kIid, mFollowedMark.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPlatinumBackground, ::cIGZWin::kIid, mPlatinumPicture.AsPPVoid());
    if (mPlatinumPicture) mPlatinumPicture->SetDelays(kPlatinumFadeTime, kPlatinumFadeTime);

    mThumbnail = new (std::nothrow) cTSWinProcThumbnail;
    if (mThumbnail && mThumbnail->AttachToChild(As<::cIGZWin>(mWindow.Get()), kPicture)) {
        mThumbnail->SetUseSmallIcon(true);
        mThumbnail->SetUsesCache(true);
    }
    SetSim(mPerson.Get());
    mVacationBenefits = FindObjectInfo(kVacationBenefitsObject);
    mWitchController = FindObjectInfo(kWitchControllerObject);
    return true;
}

bool cTSWinProcSimChooserThumbnail::OnGenMessage6(Window *window, WindowMessage *)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    mWindow = nullptr;
    mMoodColors = nullptr;
    mButton = nullptr;
    mAwayButton = nullptr;
    mPerson = nullptr;
    mThumbnail = nullptr;
    mPlatinumPicture = nullptr;
    return true;
}

bool cTSWinProcSimChooserThumbnail::OnCommand(Window *window, WindowMessage *message)
{
    switch (uint32_t(message->param1)) {
    case kCommandButtonRightClick: return OnButtonRightClick(window, message);
    case kCommandButtonClick: return OnButtonClick(window, message);
    default: return false;
    }
}

bool cTSWinProcSimChooserThumbnail::IsFollowed() { return MainToolbar()->GetFollowedObject() == mGuid; }

bool cTSWinProcSimChooserThumbnail::OnTick(Window *)
{
    if (!mPerson || !mPerson->GetSimObject()->GetObjectInfo()) return true;

    for (cIGZWinBtn *const button : {mButton.Get(), mAwayButton.Get()}) {
        if (!button) continue;
        auto *const buttonWindow = As<Window>(button->GetWindow());
        const bool enabled = !uint8_t(mPerson->GetUnidentified492Bit1());
        if (buttonWindow->IsFlagSet(cGZWin::kFlagEnabled) != enabled)
            buttonWindow->SetFlag(cGZWin::kFlagEnabled, enabled);
    }
    if (MainToolbar() && mFollowedMark) {
        if (IsFollowed()) mFollowedMark->SetVisible(true);
        else mFollowedMark->Hide();
    }
    UpdateStatus(false);
    return true;
}

// The first click selects the Sim, the next one takes the camera there. The buttons stay on: SetSelected puts them off.
bool cTSWinProcSimChooserThumbnail::OnButtonClick(Window *, WindowMessage *message)
{
    if (!IsSimButton(uint32_t(message->param2))) return false;
    if (!mSelected) {
        cITSUIBridge *const bridge = mPerson ? UIBridge() : nullptr;
        if (bridge) {
            bridge->SelectPerson(mGuid);
            mSelected = true;
        }
    } else if (cITSMainToolbar *const toolbar = MainToolbar(); toolbar && mPerson) {
        toolbar->FollowPerson(As<ifaces::cITSPerson>(mPerson.Get()));
        toolbar->SetFollowedPerson(nullptr, false);
    }
    if (mButton) mButton->SetOn();
    if (mAwayButton) mAwayButton->SetOn();
    return true;
}

bool cTSWinProcSimChooserThumbnail::OnButtonRightClick(Window *, WindowMessage *message)
{
    if (!IsSimButton(uint32_t(message->param2))) return false;
    if (cITSMainToolbar *const toolbar = MainToolbar(); toolbar && mPerson) {
        if (IsFollowed()) toolbar->SetFollowedPerson(nullptr, false);
        else if (mPerson->GetSimObject()->IsAvailable())
            toolbar->SetFollowedPerson(As<ifaces::cITSPerson>(mPerson.Get()), true);
    }
    return true;
}

// ---- cITSWinProcSimChooserThumbnail ---------------------------------------------------------------------------------

void cTSWinProcSimChooserThumbnail::SetSim(cITSPerson *person)
{
    mPerson = person;
    if (!mPerson) return;

    mIsPet = mPerson->IsPet();
    mGuid = mPerson->GetSimObject()->GetObjectInfo()->GetGUID();
    NeighborById(int16_t(mPerson->GetSimRow()))->BuildDisplayName(&mName);
    if (mThumbnail) mThumbnail->SetImageKey(mPerson.Get());
    UpdateMood();
    UpdateAspiration(true);
    UpdateSelected();
    UpdateStatus(true);
    OnTick(mWindow.Get());
}

void cTSWinProcSimChooserThumbnail::SetSelected(bool selected)
{
    mSelected = selected;
    if (!mWindow) return;
    for (cIGZWinBtn *const button : {mButton.Get(), mAwayButton.Get()}) {
        if (!button) continue;
        if (selected) button->SetOn();
        else button->SetOff();
    }
}

void cTSWinProcSimChooserThumbnail::UpdateSelected()
{
    cITSUIBridge *const bridge = mPerson ? UIBridge() : nullptr;
    if (!bridge) return;
    const cRZAutoRefCount<cITSPerson> selected(bridge->GetSelectedPerson());
    SetSelected(selected && uint32_t(selected->GetSimObject()->GetObjectInfo()->GetGUID()) == mGuid);
}

// ---- cIGZMessageTarget2 ---------------------------------------------------------------------------------------------

bool cTSWinProcSimChooserThumbnail::DoMessage(void *message)
{
    if (message == nullptr) return false;
    cRZAutoRefCount<cIGZMessage2Standard> heard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, heard.AsPPVoid())) return false;
    if (heard->GetType() != kMsgAspirationChanged) return false;

    if (IsWindowVisibleInHierarchy(As<::cIGZWin>(mWindow.Get())) && heard->HasIGZUnknown()) {
        cRZAutoRefCount<cITSPerson> person;
        if (heard->GetIGZUnknown()->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) {
            cITSObjectSelector *const info = person->GetSimObject()->GetObjectInfo();
            if (info && uint32_t(info->GetGUID()) == mGuid) UpdateAspiration(false);
        }
    }
    return true;
}

// ---- The background -------------------------------------------------------------------------------------------------

// Fades to the platinum picture and back; at once when `force` is set, as the window is new or shows another Sim. A pet has
// no aspiration.
void cTSWinProcSimChooserThumbnail::UpdateAspiration(bool force)
{
    if (!mPerson) return;
    if (mPerson->IsHuman()) {
        cITSGlobals *const globals = TSGlobals();
        cITSWantSimulator *const wants = globals ? globals->GetWantFearService() : nullptr;
        if (!wants) return;
        const bool platinum = int32_t(wants->ScoreAttributeA2(mPerson.Get(), true)) >= kPlatinumScore;
        if (platinum == mPlatinum && !force) return;
        mPlatinum = platinum;
        if (mPlatinumPicture) {
            mPlatinumPicture->SetFlag(cGZWin::kFlagFades, !force);
            mPlatinumPicture->SetFlag(cGZWin::kFlagVisible, mPlatinum);
        }
    } else if (mPerson->IsPet()) {
        // DEVIATION(ub-fix): 0x630140 hides the picture without looking whether there is one
        if (mPlatinumPicture) mPlatinumPicture->SetFlag(cGZWin::kFlagVisible, false);
    } else {
        return;
    }
    UpdateMood();
}

void cTSWinProcSimChooserThumbnail::UpdateMood()
{
    if (mPlatinum || !mPerson || !mWindow || !mMoodColors || !mThumbnail) return;
    auto *const motives = As<cITSMotives>(mPerson->GetMotives());
    if (!motives) return;

    const int16_t mood =
        std::clamp(static_cast<int16_t>(static_cast<int32_t>(motives->GetMotive(kMoodMotive))), int16_t(-kMoodLimit), kMoodLimit);
    const uint32_t rows = mMoodColors->GetHeight();
    const float rowsPerPoint = static_cast<float>(rows) / (2.0f * kMoodLimit);
    const auto fromBottom = static_cast<uint32_t>(std::floor(static_cast<float>(mood + kMoodLimit) * rowsPerPoint));

    uint32_t color = 0;
    if (mMoodColors->Lock(kReadLock)) {
        color = mMoodColors->GetPixel(0, rows - std::max(fromBottom, 1u));
        mMoodColors->Unlock(kReadLock);
    }
    mThumbnail->UpdateThumbnail(&color);
}

// ---- Where the Sim is -----------------------------------------------------------------------------------------------

void cTSWinProcSimChooserThumbnail::UpdateStatus(bool force)
{
    if (!mPerson || !mWindow) return;

    uint32_t away = uint32_t(int16_t(mPerson->GetPersonData(kPersonDataAway, kPersonDataFlag)));
    if (mIsPet) {
        if (mPerson->IsTargetCoolingDown()) away |= kPetCoolingDown;
        if (mPerson->GetPersonData(kPersonDataFlags, kPersonDataFlag) & kPetRanAway) away |= kRanAway;
    }
    const uint32_t requests = mPerson->GetPersonData(kPersonDataPersonFlags, kPersonDataFlag);
    if (requests & kRefreshStatus) {
        force = true;
        mPerson->SetPersonData(kPersonDataPersonFlags, requests & ~kRefreshStatus & 0xffff, kPersonDataFlag);
    }
    if (away == mAway && !force) return;
    mAway = away;

    ShowAwayIcon();
    if (!mButton && !mAwayButton) return;
    const cRZString text = StatusText();
    if (mButton) {
        mButton->SetTooltip(&text);
        auto *const window = As<Window>(mButton->GetWindow());
        if (mAway) window->Hide();
        else window->SetVisible(true);
    }
    if (mAwayButton) {
        mAwayButton->SetTooltip(&text);
        auto *const window = As<Window>(mAwayButton->GetWindow());
        if (mAway) window->SetVisible(true);
        else window->Hide();
    }
}

// A pet has one icon at most, a human one for each reason.
void cTSWinProcSimChooserThumbnail::ShowAwayIcon()
{
    struct Icon {
        uint32_t mAway;
        uint32_t mWindow;
    };
    if (mIsPet) {
        constexpr Icon kPetIcons[] = {
            {kRanAway, kRanAwayIcon},  {kAtWork, kAtWorkIcon},   {kPetCoolingDown, kPetCoolingDownIcon},
            {kOnTour, kOnTourIcon},    {kOnJog, kOnJogIcon},     {kOnHike, kOnHikeIcon},
            {kBanished, kBanishedIcon}, {kOnErrands, kOnErrandsIcon},
        };
        for (const uint32_t icon : {kAtWorkIcon, kRanAwayIcon, kPetCoolingDownIcon, kOnTourIcon, kOnJogIcon, kOnHikeIcon,
                                    kAtWorkForcedIcon, kBanishedIcon, kOnErrandsIcon, kAtSchoolIcon, kSnuckOutIcon})
            SetChildFlagNotify(mWindow.Get(), icon, false, false);
        for (const Icon &icon : kPetIcons) {
            if (!(mAway & icon.mAway)) continue;
            SetChildFlagNotify(mWindow.Get(), icon.mWindow, true, false);
            break;
        }
        return;
    }
    const auto show = [this](uint32_t icon, bool on) { SetChildFlagNotify(mWindow.Get(), icon, on, false); };
    show(kAtWorkIcon, (mAway & kAtWork) && !mPerson->IsAutonomyForced());
    show(kAtSchoolIcon, mAway & kAtSchool);
    show(kRanAwayIcon, mAway & kRanAway);
    show(kSnuckOutIcon, mAway & kSnuckOut);
    show(kOnTourIcon, mAway & kOnTour);
    show(kOnJogIcon, mAway & kOnJog);
    show(kOnHikeIcon, mAway & kOnHike);
    show(kAtWorkForcedIcon, (mAway & kAtWork) && mPerson->IsAutonomyForced());
    show(kBanishedIcon, mAway & kBanished);
    show(kOnErrandsIcon, mAway & kOnErrands);
    show(kPetCoolingDownIcon, false);
}

// The name, the last of the reasons the Sim is away, and what lasts only for some hours.
cRZString cTSWinProcSimChooserThumbnail::StatusText()
{
    cRZString text(mName);
    for (const AwayText &reason : kReasons) {
        if (!(mAway & reason.mAway)) continue;
        const bool atClass = reason.mAway == kAtSchool && mPerson->IsYoungAdult();
        text = mName.ToChar();
        text += " ";
        text += (atClass ? TableText(kUniversityTexts, kAtClassText, kLiveTexts)
                         : TableText(kAwayTexts, reason.mEntry, kLiveTexts))
                    .ToChar();
    }

    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const neighborhood = globals ? globals->GetNeighborhood() : nullptr;
    if (!neighborhood) return text;
    const auto neighborId = static_cast<uint16_t>(mPerson->GetPersonData(kPersonDataNeighborId, kPersonDataFlag));
    if (auto *const inventory = As<cITSInventory>(neighborhood->GetSimInventory(neighborId))) {
        AppendVacationBenefits(*inventory, text);
        AppendNiceness(*inventory, text);
    }
    return text;
}

// The tokens from the first vacation token on: the colon goes before that one's text only.
void cTSWinProcSimChooserThumbnail::AppendVacationBenefits(cITSInventory &inventory, cRZString &text)
{
    const auto first = inventory.FindToken(kVacationToken, 0, 0, 0xffff, false, 0);
    for (auto it = first; it != inventory.TokensEnd(); ++it) {
        cITSInventoryToken *const token = it->Get();
        if (token->GetGuid() != kVacationToken || int16_t(token->GetPropertyCount()) < 1) continue;
        auto property = token->PropertiesBegin();
        const auto end = token->PropertiesEnd();
        const auto benefit = static_cast<int16_t>(*property++);
        if (benefit >= kTimedBenefitCount || property == end) break;
        const int32_t hours = static_cast<int16_t>(*property) / kMinutesPerHour;

        if (!mVacationBenefits) return; // DEVIATION(ub-fix): 0x630e9a asks it for its group without looking
        const uint32_t group = mVacationBenefits->GetGroup();
        if (it == first) text += ": ";
        text += TableText(kEffectTexts, static_cast<uint16_t>(benefit + 1), group).ToChar();
        AppendHoursLeft(text, hours, kVacationHours, group);
    }
}

void cTSWinProcSimChooserThumbnail::AppendNiceness(cITSInventory &inventory, cRZString &text)
{
    for (auto it = inventory.FindToken(kNicenessToken, 0, 0, 0xffff, false, 0); it != inventory.TokensEnd(); ++it) {
        cITSInventoryToken *const token = it->Get();
        if (token->GetGuid() != kNicenessToken || int16_t(token->GetPropertyCount()) < 1 || !mWitchController) break;
        const uint16_t endDay = token->GetProperty(kNicenessEndDay);
        const uint16_t endHour = token->GetProperty(kNicenessEndHour);
        const bool nice = int16_t(token->GetProperty(kNicenessAmount)) > 0;

        const uint32_t group = mWitchController->GetGroup();
        text += TableText(kEffectTexts, nice ? kNiceText : kMeanText, group).ToChar();
        auto *const simulator = static_cast<cITSSimulator *>(TSGlobals()->GetSimulator());
        int32_t hours = endHour - simulator->GetGlobal(kHour);
        if (simulator->GetGlobal(kDay) != endDay) hours += kHoursPerDay;
        AppendHoursLeft(text, hours, kNicenessHours, group);
    }
}

// ---- The hooks' entry points ----------------------------------------------------------------------------------------

using Adapters = cTSWinProcSimChooserThumbnailAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnTick(Self *self, void *, Window *window) { return self->Self::OnTick(window); }
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
bool __fastcall Adapters::OnButtonRightClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonRightClick(window, message);
}
void __fastcall Adapters::SetSim(Face *face, void *, cITSPerson *person)
{
    static_cast<Self *>(face)->Self::SetSim(person);
}
void __fastcall Adapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
void __fastcall Adapters::UpdateAspiration(Self *self, void *, bool force) { self->UpdateAspiration(force); }
void __fastcall Adapters::UpdateMood(Self *self) { self->UpdateMood(); }
void __fastcall Adapters::UpdateSelected(Self *self) { self->UpdateSelected(); }
void __fastcall Adapters::UpdateStatus(Self *self, void *, bool force) { self->UpdateStatus(force); }
