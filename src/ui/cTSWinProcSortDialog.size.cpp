// cTSWinProcSortDialog (src/ui/cTSWinProcSortDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcSortDialog.h"

#include "gz/cIGZWin.h"

#include <windows.h> // VK_

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSortDialog_vftable=??_7cTSWinProcSortDialog@@6B@")

namespace {

constexpr uint32_t kFlagEnabled = 0x2; // cIGZWin::SetFlag
constexpr uint32_t kNone = UINT32_MAX;
constexpr uint32_t kWindowIid = 0x22ba0121; // cIGZWin

} // namespace

cTSWinProcSortDialog::cTSWinProcSortDialog() {}

cTSWinProcSortDialog::~cTSWinProcSortDialog() noexcept {}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcSortDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseUIDialog::OnGenMessage5(window, message)) return false;
    const auto find = [this](Control id, cRZAutoRefCount<ifaces::cIGZWin> &child) {
        Window()->GetChildInterfaceRecursive(id, kWindowIid, child.AsPPVoid());
    };
    find(kBackButton, mBackButton);
    find(kOnButton, mOnButton);
    find(kToFrontButton, mToFrontButton);
    find(kToEndButton, mToEndButton);
    find(kItemName, mItemName);
    find(kProductsTitle, mTitleWindow);
    if (mTitleWindow) mScriptTitle = *static_cast<const cIGZString *>(mTitleWindow->GetCaption());
    return true;
}

bool cTSWinProcSortDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mBackButton = nullptr;
    mOnButton = nullptr;
    mToFrontButton = nullptr;
    mToEndButton = nullptr;
    mGrid = nullptr;
    mTitleWindow = nullptr;
    mItemName = nullptr;
    return cTSWinProcBaseUIDialog::OnGenMessage6(window, message);
}

bool cTSWinProcSortDialog::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cTSWinProcGrid::kMsgSelectionChanged) return cTSWinProcBaseUIDialog::DoWinProcMessage(window, message);
    OnSelectionChanged();
    return true;
}

bool cTSWinProcSortDialog::OnKeyDown(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->param1) {
    case VK_LEFT:
        if (CanMoveBack()) MoveSelected(kBack);
        return true;
    case VK_UP:
        if (CanMoveBack()) MoveSelected(kToFront);
        return true;
    case VK_RIGHT:
        if (CanMoveOn()) MoveSelected(kOn);
        return true;
    case VK_DOWN:
        if (CanMoveOn()) MoveSelected(kToEnd);
        return true;
    default:
        return cTSWinProcBaseUIDialog::OnKeyDown(window, message);
    }
}

bool cTSWinProcSortDialog::OnCommandId(uint32_t id)
{
    switch (id) {
    case kCancelButton: OnCommandB(); return true;
    case kAcceptButton: OnCommandA(); return true;
    case kBackButton: MoveSelected(kBack); return true;
    case kOnButton: MoveSelected(kOn); return true;
    case kToFrontButton: MoveSelected(kToFront); return true;
    case kToEndButton: MoveSelected(kToEnd); return true;
    default: return cTSWinProcBaseUIDialog::OnCommandId(id);
    }
}

// ---- the selected item -----------------------------------------------------------------------------------------------

uint32_t cTSWinProcSortDialog::GetSelectedIndex() const { return mGrid ? mGrid->GetFirstSelectedId() : kNone; }

bool cTSWinProcSortDialog::CanMoveBack() const
{
    const uint32_t index = GetSelectedIndex();
    return index != kNone && index != 0;
}

bool cTSWinProcSortDialog::CanMoveOn() const
{
    const uint32_t index = GetSelectedIndex();
    return index != kNone && index + 1 < mGrid->GetItemCount();
}

void cTSWinProcSortDialog::MoveSelected(uint32_t direction)
{
    const uint32_t index = MoveItem(GetSelectedIndex(), direction);
    mGrid->UpdateLayout();
    mGrid->SetItemSelected(index, true, false, true);
    UpdateButtons();
}

void cTSWinProcSortDialog::OnSelectionChanged() { FillDialog(); }

void cTSWinProcSortDialog::FillDialog()
{
    ShowSelectedName();
    UpdateButtons();
}

void cTSWinProcSortDialog::UpdateButtons()
{
    const bool canMoveBack = CanMoveBack();
    mBackButton->SetFlag(kFlagEnabled, canMoveBack);
    mToFrontButton->SetFlag(kFlagEnabled, canMoveBack);
    const bool canMoveOn = CanMoveOn();
    mOnButton->SetFlag(kFlagEnabled, canMoveOn);
    mToEndButton->SetFlag(kFlagEnabled, canMoveOn);
}

void cTSWinProcSortDialog::ShowSelectedName()
{
    cRZString name;
    GetSelectedName(&name); // stays empty with none selected
    mItemName->SetCaption(&name);
}

void cTSWinProcSortDialog::ShowTitle()
{
    cRZString title;
    if (mTitleWindow && GetTitle(&title)) mTitleWindow->SetCaption(&title);
}
