// cTSWinProcInventoryNew (src/ui/cTSWinProcInventoryNew.h).
#include "ui/cTSWinProcInventoryNew.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h" // cIGZMessageServer2
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/ObjectQueries.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObject.h"
#include "ui/cTSWinProcInventory.h" // the commands, messages and token flags of the older grid
#include "ui/cTSWinProcInventoryPopup.h"
#include "ui/cTSWinProcInventoryThumbnailNew.h"
#include "ui/cTSWinProcStackableInventoryPopup.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryNew_vftable=??_7cTSWinProcInventoryNew@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryNew_grid_vftable=??_7cTSWinProcInventoryNew@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryNew_msgtarget_vftable=??_7cTSWinProcInventoryNew@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryNew_catalog_vftable=??_7cTSWinProcInventoryNew@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcInventoryNew_Constructor=??0cTSWinProcInventoryNew@@QAE@PAVcITSWinProcPanelRewards@@@Z")

namespace {

using Inventory = cTSWinProcInventory;

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr uint32_t kPopupScript = 0x49064817;
constexpr uint32_t kStackPopupScript = 0xdafe6500;
constexpr uint32_t kPopupDelay = 500; // milliseconds

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

bool IsGameUp() { return TSGlobals() && TSGlobals()->GetUIBridge(); }

cRZAutoRefCount<cRZMessage2Standard> NewMessage(uint32_t type)
{
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    return message;
}

int16_t TopTokenOf(const InventoryGroup &stack) { return static_cast<int16_t>(stack.GetLast()); }

} // namespace

cTSWinProcInventoryNew::cTSWinProcInventoryNew(cITSWinProcPanelRewards *panel) : cTSWinProcInventoryPanelBase(panel)
{
    mManager = new cTSInventoryManager(true);
}

cTSWinProcInventoryNew::~cTSWinProcInventoryNew() noexcept {}

bool cTSWinProcInventoryNew::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcInventoryPanelBase::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

void cTSWinProcInventoryNew::SendCommand(uint32_t command, uint32_t a, uint32_t b) const
{
    PostWindowMessageWords(static_cast<cIGZWin *>(mWindow->GetParent()), WindowMessage::kCommand, command, a, b);
}

cITSObject *cTSWinProcInventoryNew::LoadObject(int16_t token) { return mManager ? mManager->LoadObject(token) : nullptr; }

// ---- the grid --------------------------------------------------------------------------------------------------------

bool cTSWinProcInventoryNew::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcInventoryPanelBase::OnGenMessage5(window, message)) return false;
    if (!mManager) mManager = new cTSInventoryManager(true);
    return true;
}

bool cTSWinProcInventoryNew::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    ResetItems();
    mManager = nullptr;
    return cTSWinProcInventoryPanelBase::OnGenMessage6(window, message);
}

cTSWinProcGridThumbnail *cTSWinProcInventoryNew::CreateThumbnail() { return new cTSWinProcInventoryThumbnailNew; }

bool cTSWinProcInventoryNew::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cTSWinProcInventoryThumbnailNew> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSWinProcInventoryThumbnailNew::kIID, thumbnail.AsPPVoid())) return false;
    const InventoryGroup &stack = mGroups.At(index);
    const int16_t token = TopTokenOf(stack);
    if (token == -1) return false;
    cITSObject *const object = mManager->LoadObject(token);
    if (!object) return false;

    cRZString name;
    object->GetNameInto(&name, false);
    thumbnail->SetItem(object, index, &name, !IsItemLocked(index));
    ShowCount(thumbnail->mWindow.Get(), stack.GetCount());
    return true;
}

// How many there are of the item, when there is more than one.
void cTSWinProcInventoryNew::ShowCount(ifaces::cIGZWin *cell, int32_t count)
{
    cRZAutoRefCount<cIGZWinText> text;
    cell->GetChildInterface(cTSWinProcInventoryThumbnailNew::kCountText, cIGZWinText::kIID, text.AsPPVoid());
    if (!text) return;
    if (count < 2) {
        As<ifaces::cIGZWin>(text->GetWindow())->Hide();
        return;
    }
    cRZString caption;
    caption.Sprintf("x%d", count);
    text->SetCaption(&caption);
    As<ifaces::cIGZWin>(text->GetWindow())->SetVisible(1);
}

bool cTSWinProcInventoryNew::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    if (message->param2 != kUseButton && message->param2 != kUseButtonExpanded)
        return cTSWinProcInventoryPanelBase::OnGridCommand(window, message);
    if (static_cast<int32_t>(GetFirstSelectedIndex()) >= 0)
        MessageServer()->MessagePost(NewMessage(Inventory::kMsgUseSelectedItem).Get(), false);
    UpdateButtons();
    return true;
}

// The callout shows the selected item's stack (0x66a200).
bool cTSWinProcInventoryNew::OnItemSelected(ifaces::cIGZWin *window, const WindowMessage *message)
{
    cTSWinProcInventoryPanelBase::OnItemSelected(window, message);
    UpdateButtons();
    const uint32_t index = message->param1;
    if (!mWindow || index >= mGroups.GetCount()) return false;

    CreatePopups();
    if (mGroups.At(index).GetCount() < 2) mStackPopup->Hide();
    const cRZAutoRefCount<cITSObject> object(LoadObject(TopTokenOf(mGroups.At(index))));
    if (!object || !object->GetObjectInfo()) return false;
    ShowPopup(index, object.Get());
    AnnounceSelected(index, object.Get());
    return false;
}

void cTSWinProcInventoryNew::SelectItem(int32_t itemId)
{
    if (itemId < 0) {
        ClearSelection();
    } else {
        SetItemSelected(static_cast<uint32_t>(itemId), true, false, true);
    }
    UpdateButtons();
}

void cTSWinProcInventoryNew::AnnounceSelected(uint32_t index, cITSObject *object)
{
    const bool usable = !IsItemLocked(index) && IsItemUsable(index);
    SendCommand(Inventory::kCommandItemSelected, static_cast<int16_t>(object->GetObjectId()), usable);
}

void cTSWinProcInventoryNew::UpdateButtons()
{
    if (!mWindow) return;
    UpdateUseButton(kCollapsedControls, kUseButton);
    UpdateUseButton(kExpandedControls, kUseButtonExpanded);
}

void cTSWinProcInventoryNew::UpdateUseButton(uint32_t controls, uint32_t button)
{
    cRZAutoRefCount<ifaces::cIGZWin> half;
    if (!mWindow->GetChildInterface(controls, kWindowIid, half.AsPPVoid())) return;
    SetWindowEnabled(half.Get(), button, mItemsEnabled && !mSelectedIds.empty());
    FindChildAndSetEnabled(half.Get(), button, false);
}

// ---- the callouts ----------------------------------------------------------------------------------------------------

void cTSWinProcInventoryNew::CreatePopups()
{
    if (!mPopup) {
        mPopup = new cTSWinProcInventoryPopup(kPopupScript);
        if (!mPopup->GetPopup()->LoadWindow()) mPopup = nullptr;
    }
    if (!mStackPopup) {
        mStackPopup = new cTSWinProcStackableInventoryPopup(kStackPopupScript);
        if (!mStackPopup->GetPopup()->LoadWindow()) mStackPopup = nullptr;
    }
}

// Beside the cell of the item under the mouse, along the bottom of the header.
void cTSWinProcInventoryNew::ShowPopup(uint32_t index, cITSObject *object)
{
    InventoryGroup &stack = mGroups.At(index);
    const bool isSingle = stack.GetCount() < 2;
    ifaces::cIGZWin *const header = mHeaderWin[mExpanded].Get();
    ifaces::cIGZWin *const items = mThumbArea[mExpanded].Get();
    if (header && items) {
        const int32_t left = items->GetScreenAreaPtr()[0];
        const auto width = static_cast<uint32_t>(items->GetWidth());
        cITSWinProcPopup *const popup = isSingle ? mPopup->GetPopup() : mStackPopup->GetPopup();
        popup->SetAnchorPosition(left, header->GetScreenAreaPtr()[3], width);
    }
    const uint32_t cellIndex = GetFirstSelectedIndex() % mVisibleCellCount;
    if (cellIndex >= mCells.size()) return;
    ifaces::cIGZWin *const cell = mCells[cellIndex].mWindow.Get();
    if (isSingle) {
        ShowSingle(cell, object);
    } else {
        ShowStack(cell, stack);
    }
}

void cTSWinProcInventoryNew::ShowSingle(ifaces::cIGZWin *cell, cITSObject *object)
{
    mPopup->GetPopup()->SetAvoidRect(cell->GetScreenAreaPtr());
    cRZString name;
    cRZString description;
    object->GetNameInto(&name, false);
    object->GetDescriptionInto(&description, true);
    mPopup->SetItem(nullptr, object, &name, &description);
    mPopup->GetPopup()->SetParentWindow(As<cIGZUnknown>(mWindow.Get()));
    mPopup->GetPopup()->RequestShow(cell, kPopupDelay);
}

// Clear of the whole grid, since the player has to reach the callout to pick from it.
void cTSWinProcInventoryNew::ShowStack(ifaces::cIGZWin *cell, InventoryGroup &stack)
{
    mStackPopup->GetPopup()->SetAvoidRect(mWindow->GetScreenAreaPtr());
    mStackPopup->SetStack(mManager.Get(), &stack);
    mStackPopup->GetPopup()->SetParentWindow(As<cIGZUnknown>(mWindow.Get()));
    mStackPopup->GetPopup()->RequestShow(cell, kPopupDelay);
}

// ---- opening and closing ---------------------------------------------------------------------------------------------

void cTSWinProcInventoryNew::SetOpen(bool open, int16_t personId)
{
    if (open == mOpen) return;
    mOpen = open;
    if (open) {
        SetPersonId(personId);
        Open();
    } else {
        Close();
        SetPersonId(0);
    }
}

void cTSWinProcInventoryNew::Open()
{
    if (mWindow) {
        if (mPopup) mPopup->GetPopup()->Hide();
        LoadItems();
    }
    UpdateLayout();
    if (mWindow && IsEmpty()) SendCommand(Inventory::kCommandInventoryEmpty);
    UpdateButtons();
}

void cTSWinProcInventoryNew::Close()
{
    if (mPopup) mPopup->GetPopup()->Hide();
    ResetItems();
    RecheckWants();
}

void cTSWinProcInventoryNew::LoadItems()
{
    if (!IsGameUp() || !mManager) return;
    cITSInventory *const inventory = GetInventory();
    mGroups.Reset(inventory);
    mManager->SetInventory(inventory);
    if (!inventory) return;
    int16_t index = 0;
    const auto end = inventory->TokensEnd();
    for (auto entry = inventory->TokensBegin(); entry != end; ++entry, ++index) {
        const cRZAutoRefCount<cITSInventoryToken> token(entry->Get());
        if (!token) continue;
        const uint16_t flags = token->GetFlags();
        const bool isOut = flags & (Inventory::kTokenHidden | Inventory::kTokenTaken);
        if (!isOut && (flags & Inventory::kTokenShown)) AddToken(index);
    }
}

void cTSWinProcInventoryNew::ResetItems()
{
    if (mManager) mManager->Reset();
    mGroups.Clear();
}

void cTSWinProcInventoryNew::AddToken(int16_t token) { mGroups.Add(token); }

// ---- to and from the world -------------------------------------------------------------------------------------------

void cTSWinProcInventoryNew::PutObject(int16_t objectId)
{
    const int16_t index = mManager->ReturnObject(objectId);
    ScrollToIndex(static_cast<uint32_t>(mGroups.Add(index)));
    const cRZAutoRefCount<cITSInventoryToken> token(GetInventory()->GetTokenAt(index));
    if (!token) return;
    MessageServer()->MessageSend(NewMessage(Inventory::kMsgItemReturned).Get());
    const cRZAutoRefCount<cITSObject> object(ObjectOf(objectId));
    object->RemoveFromContainerSlot(true, false);
}

void cTSWinProcInventoryNew::SetItemTaken(int16_t objectId, bool taken)
{
    const uint32_t selected = GetFirstSelectedIndex();
    const int16_t index = mManager->FindToken(objectId);
    if (index < 0) return;
    cITSInventoryToken *const token = GetInventory()->GetTokenAt(index);
    if (!token) return;
    if (taken) {
        token->AddFlags(Inventory::kTokenTaken);
        mGroups.Remove(index);
        ClearSelection();
        UpdateLayout();
        if (mGroups.GetCount() == 0) SendCommand(Inventory::kCommandInventoryEmpty);
    } else {
        token->ClearFlags(Inventory::kTokenTaken);
        token->AddFlags(Inventory::kTokenShown);
        mGroups.Add(index);
        ClearSelection();
        UpdateLayout();
        if (GetItemCount() == 1) MessageServer()->MessagePost(NewMessage(kMsgFirstItem).Get(), false);
    }
    if (mWindow && mWindow->GetParent()) SendCommand(Inventory::kCommandItemsChanged);
    ShowSelection(selected);
    mPopup->GetPopup()->Hide();
    UpdateButtons();
}

// Selects the item that now has the index of the one selected before, if there is one.
void cTSWinProcInventoryNew::ShowSelection(uint32_t index)
{
    const bool isItem = index < mGroups.GetCount();
    if (isItem && mGroups.At(index).GetCount() >= 2) {
        mStackPopup->SetStack(mManager.Get(), &mGroups.At(index));
        mStackPopup->GetPopup()->Show();
    } else {
        mStackPopup->Hide();
    }
    if (!isItem) return;
    SetItemSelected(index, true, false, true);
    const cRZAutoRefCount<cITSObject> object(LoadObject(TopTokenOf(mGroups.At(index))));
    if (object) AnnounceSelected(index, object.Get());
}
