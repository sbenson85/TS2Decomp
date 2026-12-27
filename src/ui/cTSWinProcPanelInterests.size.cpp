// cTSWinProcPanelInterests (src/ui/cTSWinProcPanelInterests.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelInterests.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSWinProcInterestThumbnail.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelInterests_Constructor=??0cTSWinProcPanelInterests@@QAE@_N@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelInterests_Destructor=??1cTSWinProcPanelInterests@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelInterests_vftable=??_7cTSWinProcPanelInterests@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelInterests_grid_vftable=??_7cTSWinProcPanelInterests@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelInterests_msgtarget_vftable=??_7cTSWinProcPanelInterests@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelInterests_face_vftable=??_7cTSWinProcPanelInterests@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelInterests_panel_vftable=??_7cTSWinProcPanelInterests@@6BcITSWinProcPanelInterests@@@")

namespace {

constexpr uint32_t kMsgInterestsChanged = 0xec448991; // what cTSUIBridge sends for its kRefreshInterests
constexpr uint32_t kMsgSizeChanged = 0x2c6b2ef8;      // a command (WindowMessage::kCommand) for the size listener

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kWinProcIid = 0x22e85d8e;

constexpr uint32_t kFirstInterestData = 0x7c; // of a person: the interests follow each other
constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kNameTable = 0x8c;
constexpr uint16_t kDescriptionTable = 0x8f;

struct InterestTexts {
    uint32_t mCount;
    uint16_t mFirstName;        // entries of the two tables
    uint16_t mFirstDescription;
};
constexpr InterestTexts kHumanInterests = {18, 1, 1};
constexpr InterestTexts kPetInterests = {9, 0x16, 0x14};

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelInterests::cTSWinProcPanelInterests(bool forHumans) : mForHumans(forHumans)
{
    mWindowMessages.mIds.insert(kMsgInterestsChanged);
}

cTSWinProcPanelInterests::~cTSWinProcPanelInterests() noexcept {}

cITSWinProcPanelInterests *__cdecl cTSWinProcPanelInterests::Create() { return new cTSWinProcPanelInterests(true); }

bool cTSWinProcPanelInterests::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcPanelInterests::kIid) *ppv = static_cast<cITSWinProcPanelInterests *>(this);
    else if (riid == cITSWinProcUCPSubPanel::kIID) *ppv = static_cast<cITSWinProcUCPSubPanel *>(this);
    else return cTSWinProcGrid::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelInterests::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mThumbMarginX[0] = mThumbMarginX[1] = 0;
    mThumbMarginY[0] = 0;
    mThumbMarginY[1] = 5;
    mMaxCells[0] = 9;
    mMaxCells[1] = 18;
    mRows[0] = 3;
    mRows[1] = 6;
    SetFlags(kFlagAllowHorizontalResizing, false);
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    ListInterests();
    return true;
}

bool cTSWinProcPanelInterests::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mInterests.clear();
    mSizeListener = nullptr;
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcPanelInterests::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != kMsgInterestsChanged) return cTSWinProcGrid::DoWinProcMessage(window, message);
    if (IsWindowVisibleInHierarchy(As<cIGZWin>(window))) RefreshCells();
    return true;
}

void cTSWinProcPanelInterests::OnSizeChanged()
{
    if (mSizeListener) SendWindowMessageValues(mSizeListener.Get(), WindowMessage::kCommand, kMsgSizeChanged, 0, 0);
}

// ---- the cells -------------------------------------------------------------------------------------------------------

cRZAutoRefCount<cITSWinProcInterestThumbnail> cTSWinProcPanelInterests::ThumbnailOf(const GridCell &cell)
{
    cRZAutoRefCount<cITSWinProcInterestThumbnail> thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(cITSWinProcInterestThumbnail::kIid, thumbnail.AsPPVoid());
    return thumbnail;
}

bool cTSWinProcPanelInterests::CreateCell(ifaces::cIGZWin *window, GridCell *cell)
{
    const cRZAutoRefCount<cITSWinProcInterestThumbnail> thumbnail(new cTSWinProcInterestThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(kWinProcIid, procedure.AsPPVoid()) ||
        !LoadUIScript(kCellScript, As<cIGZUnknown>(window), procedure.Get(), nullptr, true))
        return false;
    cell->mWindow = As<ifaces::cIGZWin>(thumbnail->GetWindow());
    thumbnail->QueryInterface(kUnknownIid, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

bool cTSWinProcPanelInterests::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mInterests.size()) return false;
    const cRZAutoRefCount<cITSWinProcInterestThumbnail> thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    const Interest &interest = mInterests[index];
    thumbnail->SetInterest(interest.mPersonData);
    thumbnail->SetTexts(interest.mName, interest.mDescription);
    return true;
}

void cTSWinProcPanelInterests::HideCell(GridCell *cell)
{
    if (cell->mWindow) As<cIGZWin>(cell->mWindow.Get())->Hide();
    if (const auto thumbnail = ThumbnailOf(*cell)) thumbnail->SetInterest(0);
}

void cTSWinProcPanelInterests::RefreshCells()
{
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->Refresh();
    }
}

void cTSWinProcPanelInterests::ListInterests()
{
    const InterestTexts &texts = mForHumans ? kHumanInterests : kPetInterests;
    mInterests.resize(texts.mCount);
    for (uint16_t i = 0; i < texts.mCount; ++i) {
        Interest &interest = mInterests[i];
        interest.mPersonData = kFirstInterestData + i;
        interest.mName = vacation_ui::TableText(kNameTable, texts.mFirstName + i, kTextGroup).ToChar();
        interest.mDescription = vacation_ui::TableText(kDescriptionTable, texts.mFirstDescription + i, kTextGroup).ToChar();
    }
}

// ---- the user control panel's side -----------------------------------------------------------------------------------

RZUnknownSlot *cTSWinProcPanelInterests::SetFirst(void *object)
{
    mSizeListener = static_cast<ifaces::cIGZWin *>(object);
    return nullptr; // the caller ignores it
}

RZUnknownSlot *cTSWinProcPanelInterests::SetSecond(void *window)
{
    mWindow = static_cast<ifaces::cIGZWin *>(window);
    return nullptr; // the caller ignores it
}

void cTSWinProcPanelInterests::SetShown(bool shown)
{
    if (mWindow) {
        if (shown) As<cIGZWin>(mWindow.Get())->SetVisible(1);
        else As<cIGZWin>(mWindow.Get())->Hide();
    }
    if (shown) UnidentifiedPanel4();
}

bool cTSWinProcPanelInterests::IsShown() { return mWindow && As<cIGZWin>(mWindow.Get())->IsVisible(); }

void cTSWinProcPanelInterests::SetWantsShown(uint32_t look)
{
    if (!mWindow) return;
    SetChildFlagNotify(mWindow.Get(), kWantsShownFrameA, look, 0);
    SetChildFlagNotify(mWindow.Get(), kWantsHiddenFrameA, look ^ 1, 0);
    SetChildFlagNotify(mWindow.Get(), kWantsShownFrameB, look, 0);
    SetChildFlagNotify(mWindow.Get(), kWantsHiddenFrameB, look ^ 1, 0);
}
