// cTSWinProcMotiveBar (src/ui/cTSWinProcMotiveBar.h). Built /O1 as the game's.
#include "ui/cTSWinProcMotiveBar.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWinBtn.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSString.h"
#include "ui/LivePanelHelpers.h" // SetStopwatchMode
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandManager.h"    // IsWindowVisibleInHierarchy
#include "ui/cTSWinProcVanityDialog.h" // HasFixedHair

#include <cstdlib>

#pragma comment(linker, "/alternatename:_cTSWinProcMotiveBar_Constructor=??0cTSWinProcMotiveBar@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcMotiveBar_Destructor=??1cTSWinProcMotiveBar@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMotiveBar_vftable=??_7cTSWinProcMotiveBar@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMotiveBar_motive_vftable=??_7cTSWinProcMotiveBar@@6BcITSWinProcMotiveBar@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMotiveBar_message_vftable=??_7cTSWinProcMotiveBar@@6BcIGZMessageTarget2@@@")

namespace {

// The bridge's request to show the mood anew: 0x622b36 (DoWinProcMessage) shows the person's level again.
constexpr uint32_t kMsgRefreshMood = 0x7ab56431;
constexpr uint32_t kMsgObjectDeleted = 0x82; // data 1: the object's id

constexpr int32_t kStopwatchMilliseconds = 4;
constexpr uint32_t kRecordInterval = 500;
constexpr size_t kRecordedLevels = 10;

constexpr uint32_t kSpeciesData = 0xba;
enum Species : int16_t { kHuman = 0, kLargeDog = 1, kSmallDog = 2, kCat = 3 };

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kMotiveTexts = 0x82;
constexpr uint16_t kServoTexts = 0xda;

class TableText : public cTSString {
public:
    TableText(uint16_t table, uint16_t entry) { Construct(table, entry, kTextGroup, kStringTableType); }
};

} // namespace

cITSWinProcMotiveBar *__cdecl cTSWinProcMotiveBar::Create() { return new cTSWinProcMotiveBar; }

cTSWinProcMotiveBar::cTSWinProcMotiveBar()
{
    mRecordWatch.Construct(kStopwatchMilliseconds);
    mWindowMessages.mIds.insert(kMsgRefreshMood);
    mMessageIds.insert(kMsgObjectDeleted);
}

cTSWinProcMotiveBar::~cTSWinProcMotiveBar() noexcept {}

bool cTSWinProcMotiveBar::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cIGZMessageTarget2::kMessageTarget2Iid) *ppv = static_cast<cIGZMessageTarget2 *>(this);
    else if (riid == cITSWinProcMotiveBar::kIID) *ppv = static_cast<cITSWinProcMotiveBar *>(this);
    else return cRZWinProc4::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcMotiveBar::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->SetFlag(cGZWin::kFlagTimerWindow, true);

    cRZAutoRefCount<cIGZWinGen> genericWindow;
    if (mWindow->QueryInterface(cIGZWinGen::kIID, genericWindow.AsPPVoid()))
        genericWindow->SetGenFlag(cIGZWinGen::kFlagNoOutline, true);
    if (!LoadUIScript(kScript, mWindow.Get(), nullptr, nullptr, true)) return false;

    const auto findArrow = [this](Control control, cIGZWin *&arrow) {
        cRZAutoRefCount<cIGZWin> found;
        if (!mWindow->GetChildInterface(control, cIGZWin::kIid, found.AsPPVoid())) return;
        found->SetFlag(cGZWin::kFlagFades, true);
        arrow = found.Get();
    };
    findArrow(kFallingArrow1, mFallingArrows[0]);
    findArrow(kFallingArrow2, mFallingArrows[1]);
    findArrow(kFallingArrow3, mFallingArrows[2]);
    findArrow(kRisingArrow1, mRisingArrows[0]);
    findArrow(kRisingArrow2, mRisingArrows[1]);
    findArrow(kRisingArrow3, mRisingArrows[2]);

    if (mWindow->GetChildInterface(kFillBar, cIGZWinGen::kIID, genericWindow.AsPPVoid()) &&
        static_cast<uint8_t>(
            GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cITSWinProcFillBar::kIid, mBar.AsPPVoid()))) {
        mBar->SetOrientation(cITSWinProcFillBar::kHorizontal);
        mBar->SetMin(-100);
        mBar->SetMax(100);
        mBar->SetEditable(TSGlobals()->TestingCheatsEnabled());
        mBar->SetHostWindow(As<ifaces::cIGZWin>(mWindow.Get()));
        genericWindow->SetWinProc(mBar->AsWinProc());
    }
    ShowTexts();
    return true;
}

bool cTSWinProcMotiveBar::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    mWindow = nullptr;
    mPerson = nullptr;
    mBar = nullptr;
    return true;
}

bool cTSWinProcMotiveBar::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!IsWindowVisibleInHierarchy(As<cIGZWin>(window)) || message->id != kMsgRefreshMood)
        return cRZWinProc4::DoWinProcMessage(window, message);
    UpdateLevel();
    return true;
}

// The player dragged the bar.
bool cTSWinProcMotiveBar::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (static_cast<uint32_t>(message->param1) != cITSWinProcFillBar::kValueChanged) return false;
    if (mBar && mPerson && mBar->IsChanged()) {
        mBar->SetChanged(false);
        if (mIsMotive) mPerson->SetMotive(mNeed, static_cast<float>(mBar->GetValue()));
        else mPerson->SetPersonData(mNeed, mBar->GetValue(), 1);
    }
    return true;
}

bool cTSWinProcMotiveBar::OnTick(ifaces::cIGZWin *)
{
    if (IsWindowVisibleInHierarchy(mWindow.Get()) && mPerson && mRecordWatch.IsRunning() &&
        mRecordWatch.Elapsed() >= kRecordInterval) {
        RecordLevel();
        UpdateArrows();
        mRecordWatch.Restart();
    }
    return true;
}

// ---- the person ------------------------------------------------------------------------------------------------------

void cTSWinProcMotiveBar::Refresh()
{
    if (IsWindowVisibleInHierarchy(mWindow.Get())) ShowSelectedPerson();
}

void cTSWinProcMotiveBar::ShowSelectedPerson()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const bridge = globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
    if (!bridge) return;

    mPerson = bridge->GetSelectedPerson();
    mLevels.clear();
    mAverages.clear();
    mLevelSum = 0;
    mShownTrend = 0;
    HideArrows();
    mRecordWatch.Restart();
    UpdateTexts();
    UpdateLevel();
}

bool cTSWinProcMotiveBar::DoMessage(void *message)
{
    if (!mWindow || !mWindow->IsVisible() || !message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid()) ||
        standard->GetType() != kMsgObjectDeleted)
        return false;
    if (mPerson && static_cast<int16_t>(mPerson->GetSimObject()->GetObjectId()) == static_cast<int32_t>(standard->GetData1()))
        mPerson = nullptr;
    return true;
}

int16_t cTSWinProcMotiveBar::CurrentLevel() const
{
    if (mIsMotive) return static_cast<int16_t>(static_cast<int32_t>(mPerson->GetMotive(mNeed)));
    return static_cast<int16_t>(mPerson->GetPersonData(mNeed, 1));
}

void cTSWinProcMotiveBar::UpdateLevel()
{
    if (mPerson && mBar) mBar->SetValue(CurrentLevel(), false, false);
}

// ---- the texts -------------------------------------------------------------------------------------------------------

cTSWinProcMotiveBar::TextEntries cTSWinProcMotiveBar::TextsOf(uint32_t need, bool isSim, cITSPerson *person)
{
    const auto entries = [](uint16_t name, uint16_t description) {
        return TextEntries{kMotiveTexts, name, description};
    };
    switch (need) {
    case kScratch:
        switch (person ? static_cast<int16_t>(person->GetPersonData(kSpeciesData, 1)) : kHuman) {
        case kLargeDog:
        case kSmallDog: return entries(0x25, 0x26);
        case kCat: return entries(0x23, 0x24);
        default: return entries(0, 0);
        }
    case kEnergy: return isSim ? entries(4, 5) : entries(0x17, 0x18);
    case kComfort: return isSim ? entries(6, 7) : entries(0x19, 0x1a);
    case kHunger: return isSim ? entries(2, 3) : entries(0x15, 0x16);
    case kHygiene:
        if (HasFixedHair(person)) return entries(0x28, 0x29);
        return isSim ? entries(10, 11) : entries(0x1d, 0x1e);
    case kBladder: return isSim ? entries(14, 15) : entries(0x21, 0x22);
    case kEnvironment: return entries(16, 17);
    case kSocial:
        if (HasFixedHair(person)) return entries(0x2a, 0x2b);
        return isSim ? entries(12, 13) : entries(0x1f, 0x20);
    case kFun: return isSim ? entries(8, 9) : entries(0x1b, 0x1c);
    case kServoPowerData: return {kServoTexts, 1, 2};
    case kSunlightData: return entries(0x2c, 0x2d);
    default: return entries(0, 0);
    }
}

void cTSWinProcMotiveBar::SetMotive(uint32_t motive, bool isSim)
{
    mNeed = motive;
    SetTexts(TextsOf(motive, isSim, mPerson.Get()));
}

void cTSWinProcMotiveBar::SetPersonData(uint32_t index)
{
    mIsMotive = false;
    SetMotive(index, true);
}

void cTSWinProcMotiveBar::UpdateTexts()
{
    if (!mPerson) return;
    switch (mNeed) {
    case kEnergy:
    case kComfort:
    case kHunger:
    case kBladder:
    case kEnvironment:
    case kFun:
    case kServoPowerData:
    case kSunlightData: return; // SetMotive's stay
    default: SetTexts(TextsOf(mNeed, mPerson->IsHuman(), mPerson.Get()));
    }
}

void cTSWinProcMotiveBar::SetTexts(const TextEntries &entries)
{
    mName.Copy(TableText(entries.mTable, entries.mName).mString);
    mDescription.Copy(TableText(entries.mTable, entries.mDescription).mString);
    ShowTexts();
}

void cTSWinProcMotiveBar::ShowTexts()
{
    if (!mWindow) return;
    cRZAutoRefCount<cIGZWinBtn> button;
    if (mWindow->GetChildInterface(kNameButton, cIGZWinBtn::kIID, button.AsPPVoid())) {
        button->SetCaption(&mName);
        button->SetTooltip(&mDescription);
    }
    if (mBar && mBar->GetWindow()) As<cIGZWin>(mBar->GetWindow())->SetCaption(&mDescription);
}

// ---- the arrows ------------------------------------------------------------------------------------------------------

void cTSWinProcMotiveBar::RecordLevel()
{
    if (!mPerson) return;
    const int32_t level = CurrentLevel();
    if (mLevels.size() >= kRecordedLevels) {
        mLevelSum -= mLevels.front();
        mLevels.erase(mLevels.begin());
        mAverages.erase(mAverages.begin());
    }
    mLevels.push_back(level);
    mLevelSum += level;
    const float average = static_cast<float>(mLevelSum) / static_cast<float>(mLevels.size());
    mAverages.push_back(static_cast<int32_t>(average < 0.0f ? average - 0.5f : average + 0.5f));
}

int32_t cTSWinProcMotiveBar::Trend() const
{
    if (mAverages.empty()) return 0;
    const int32_t change = mAverages.back() - mAverages.front();
    if (change == 0) return 0;
    const int32_t speed = std::abs(change);
    const int32_t arrows = speed <= 2 ? 1 : speed <= 4 ? 2 : 3;
    return change < 0 ? -arrows : arrows;
}

void cTSWinProcMotiveBar::UpdateArrows()
{
    const int32_t oldTrend = mShownTrend;
    mShownTrend = Trend();
    if (mShownTrend == 0) HideArrows();

    cIGZWin *const *const arrows = mShownTrend < 0 ? mFallingArrows : mRisingArrows;
    const int32_t oldCount = std::abs(oldTrend);
    const int32_t count = std::abs(mShownTrend);
    const bool turned = mShownTrend == 0 || oldTrend == 0 || (mShownTrend < 0) != (oldTrend < 0);
    if (turned) {
        cIGZWin *const *const oldArrows = oldTrend < 0 ? mFallingArrows : mRisingArrows;
        for (int32_t i = 0; i < oldCount; ++i) oldArrows[i]->Hide();
        for (int32_t i = 0; i < count; ++i) arrows[i]->SetVisible(true);
    } else if (count > oldCount) {
        for (int32_t i = oldCount - 1; i < count; ++i) arrows[i]->SetVisible(true); // the last one again too
    } else {
        for (int32_t i = oldCount - 1; i >= count; --i) arrows[i]->Hide();
    }
}

void cTSWinProcMotiveBar::HideArrows()
{
    for (cIGZWin *const arrow : mFallingArrows)
        if (arrow) arrow->Hide();
    for (cIGZWin *const arrow : mRisingArrows)
        if (arrow) arrow->Hide();
}
