// cTSWinProcPanelHobbyEnthusiasm (src/ui/cTSWinProcPanelHobbyEnthusiasm.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelHobbyEnthusiasm.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSWinProcEnthusiasmThumbnail.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelHobbyEnthusiasm_Constructor=??0cTSWinProcPanelHobbyEnthusiasm@@QAE@_N@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelHobbyEnthusiasm_Destructor=??1cTSWinProcPanelHobbyEnthusiasm@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelHobbyEnthusiasm_vftable=??_7cTSWinProcPanelHobbyEnthusiasm@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelHobbyEnthusiasm_grid_vftable=??_7cTSWinProcPanelHobbyEnthusiasm@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelHobbyEnthusiasm_msgtarget_vftable=??_7cTSWinProcPanelHobbyEnthusiasm@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelHobbyEnthusiasm_face_vftable=??_7cTSWinProcPanelHobbyEnthusiasm@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelHobbyEnthusiasm_panel_vftable=??_7cTSWinProcPanelHobbyEnthusiasm@@6BcITSWinProcPanelHobbyEnthusiasm@@@")

namespace {

constexpr uint32_t kMsgEnthusiasmChanged = 0x33de9a8d; // what cTSUIBridge sends for its kRefreshEnthusiasm
constexpr uint32_t kMsgSizeChanged = 0x2c6b2ef8;       // a command (WindowMessage::kCommand) for the size listener

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kWinProcIid = 0x22e85d8e;

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kNameTable = 0xf2;
constexpr uint16_t kDescriptionTable = 0xf3;

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelHobbyEnthusiasm::cTSWinProcPanelHobbyEnthusiasm(bool forHumans) : mForHumans(forHumans)
{
    mWindowMessages.mIds.insert(kMsgEnthusiasmChanged);
}

cTSWinProcPanelHobbyEnthusiasm::~cTSWinProcPanelHobbyEnthusiasm() noexcept {}

bool cTSWinProcPanelHobbyEnthusiasm::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcPanelHobbyEnthusiasm::kIid) *ppv = static_cast<cITSWinProcPanelHobbyEnthusiasm *>(this);
    else if (riid == cITSWinProcUCPSubPanel::kIID) *ppv = static_cast<cITSWinProcUCPSubPanel *>(this);
    else return cTSWinProcGrid::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelHobbyEnthusiasm::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mThumbMarginX[0] = mThumbMarginX[1] = 0;
    mThumbMarginY[0] = 0;
    mThumbMarginY[1] = 5;
    mMaxCells[0] = mMaxCells[1] = kHobbyCount;
    mRows[0] = mRows[1] = 5;
    SetFlags(kFlagAllowHorizontalResizing, false);
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    if (cITSGlobals *const globals = TSGlobals()) mBridge = static_cast<cITSUIBridge *>(globals->GetUIBridge());
    ListHobbies();
    return true;
}

bool cTSWinProcPanelHobbyEnthusiasm::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mHobbies.clear();
    mSizeListener = nullptr;
    mBridge = nullptr;
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcPanelHobbyEnthusiasm::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != kMsgEnthusiasmChanged) return cTSWinProcGrid::DoWinProcMessage(window, message);
    if (IsWindowVisibleInHierarchy(As<cIGZWin>(window))) RefreshCells();
    return true;
}

void cTSWinProcPanelHobbyEnthusiasm::OnSizeChanged()
{
    if (mSizeListener) SendWindowMessageValues(mSizeListener.Get(), WindowMessage::kCommand, kMsgSizeChanged, 0, 0);
}

// ---- the cells -------------------------------------------------------------------------------------------------------

cRZAutoRefCount<cITSWinProcEnthusiasmThumbnail> cTSWinProcPanelHobbyEnthusiasm::ThumbnailOf(const GridCell &cell)
{
    cRZAutoRefCount<cITSWinProcEnthusiasmThumbnail> thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(cITSWinProcEnthusiasmThumbnail::kIid, thumbnail.AsPPVoid());
    return thumbnail;
}

bool cTSWinProcPanelHobbyEnthusiasm::CreateCell(ifaces::cIGZWin *window, GridCell *cell)
{
    const cRZAutoRefCount<cITSWinProcEnthusiasmThumbnail> thumbnail(new cTSWinProcEnthusiasmThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(kWinProcIid, procedure.AsPPVoid()) ||
        !LoadUIScript(kCellScript, As<cIGZUnknown>(window), procedure.Get(), nullptr, true))
        return false;
    cell->mWindow = As<ifaces::cIGZWin>(thumbnail->GetWindow());
    thumbnail->QueryInterface(kUnknownIid, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

bool cTSWinProcPanelHobbyEnthusiasm::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mHobbies.size()) return false;
    const cRZAutoRefCount<cITSWinProcEnthusiasmThumbnail> thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    const Hobby &hobby = mHobbies[index];
    thumbnail->SetHobby(hobby.mPersonData);
    thumbnail->SetTexts(hobby.mName, hobby.mDescription);
    return true;
}

void cTSWinProcPanelHobbyEnthusiasm::HideCell(GridCell *cell)
{
    if (cell->mWindow) As<cIGZWin>(cell->mWindow.Get())->Hide();
    if (const auto thumbnail = ThumbnailOf(*cell)) thumbnail->SetHobby(0);
}

void cTSWinProcPanelHobbyEnthusiasm::RefreshCells()
{
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (!mCells[i].mWinProc) continue;
        const cRZAutoRefCount<cITSInventoryToken> token = SelectedSimsHobbyToken(mBridge.Get());
        if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->Refresh(token.Get());
    }
}

void cTSWinProcPanelHobbyEnthusiasm::ListHobbies()
{
    mHobbies.resize(kHobbyCount);
    for (uint16_t i = 0; i < kHobbyCount; ++i) {
        Hobby &hobby = mHobbies[i];
        hobby.mPersonData = cTSWinProcEnthusiasmPopup::kFirstEnthusiasm + i;
        hobby.mName = vacation_ui::TableText(kNameTable, i + 1, kTextGroup).ToChar();
        hobby.mDescription = vacation_ui::TableText(kDescriptionTable, i + 1, kTextGroup).ToChar();
    }
}

// ---- the user control panel's side -----------------------------------------------------------------------------------

RZUnknownSlot *cTSWinProcPanelHobbyEnthusiasm::SetFirst(void *object)
{
    mSizeListener = static_cast<ifaces::cIGZWin *>(object);
    return nullptr; // the caller ignores it
}

RZUnknownSlot *cTSWinProcPanelHobbyEnthusiasm::SetSecond(void *window)
{
    mWindow = static_cast<ifaces::cIGZWin *>(window);
    return nullptr; // the caller ignores it
}

void cTSWinProcPanelHobbyEnthusiasm::SetShown(bool shown)
{
    if (mWindow) {
        if (shown) As<cIGZWin>(mWindow.Get())->SetVisible(1);
        else As<cIGZWin>(mWindow.Get())->Hide();
    }
    if (shown) UnidentifiedPanel4();
}

bool cTSWinProcPanelHobbyEnthusiasm::IsShown() { return mWindow && As<cIGZWin>(mWindow.Get())->IsVisible(); }

void cTSWinProcPanelHobbyEnthusiasm::SetWantsShown(uint32_t look)
{
    if (!mWindow) return;
    SetChildFlagNotify(mWindow.Get(), kWantsShownFrameA, look, 0);
    SetChildFlagNotify(mWindow.Get(), kWantsHiddenFrameA, look ^ 1, 0);
    SetChildFlagNotify(mWindow.Get(), kWantsShownFrameB, look, 0);
    SetChildFlagNotify(mWindow.Get(), kWantsHiddenFrameB, look ^ 1, 0);
}
