// cTSWinProcPanelMemories (src/ui/cTSWinProcPanelMemories.h). Built /O1 as the game's.
#include "ui/cTSWinProcPanelMemories.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZUnknownList.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSMemorySimulator.h"
#include "ui/RelationshipParts.h" // kButtonClicked
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSWinProcMemoryThumbnail.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelMemories_Constructor=??0cTSWinProcPanelMemories@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelMemories_Destructor=??1cTSWinProcPanelMemories@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelMemories_vftable=??_7cTSWinProcPanelMemories@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelMemories_grid_vftable=??_7cTSWinProcPanelMemories@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelMemories_msgtarget_vftable=??_7cTSWinProcPanelMemories@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelMemories_face_vftable=??_7cTSWinProcPanelMemories@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelMemories_panel_vftable=??_7cTSWinProcPanelMemories@@6BcITSWinProcPanelMemories@@@")

using relationship_ui::kButtonClicked;

namespace {

constexpr uint32_t kMsgMoodChanged = 0xeddeaf8d; // what cTSUIBridge sends for its kMoodChanged

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kWinProcIid = 0x22e85d8e;

constexpr uint32_t kMementosOption = 0x400; // HasOptionBits: the pack with vacation mementos is there

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelMemories::cTSWinProcPanelMemories() { mWindowMessages.mIds.insert(kMsgMoodChanged); }

cTSWinProcPanelMemories::~cTSWinProcPanelMemories() noexcept {}

bool cTSWinProcPanelMemories::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcPanelMemories::kIid) *ppv = static_cast<cITSWinProcPanelMemories *>(this);
    else if (riid == cITSWinProcUCPSubPanel::kIID) *ppv = static_cast<cITSWinProcUCPSubPanel *>(this);
    else return cTSWinProcGrid::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelMemories::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mThumbMarginX[0] = mThumbMarginX[1] = 0;
    mThumbMarginY[0] = mThumbMarginY[1] = 0;
    mMaxCells[0] = 6;
    mMaxCells[1] = 12;
    mRows[0] = 2;
    mRows[1] = 4;
    SetFlags(kFlagAllowHorizontalResizing, false);
    SetWindowEnabled(window, kMementosButton, static_cast<uint8_t>(appinit::HasOptionBits(kMementosOption)));
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;
    mWindowMessages.AddNotifications(nullptr, As<cIGZUnknown>(window));
    return true;
}

bool cTSWinProcPanelMemories::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindowMessages.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMemories.clear();
    if (mDescription) {
        mDescription->AsPopup()->DestroyWindow();
        mDescription = nullptr;
    }
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcPanelMemories::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != kMsgMoodChanged) return cTSWinProcGrid::DoWinProcMessage(window, message);
    if (IsWindowVisibleInHierarchy(As<cIGZWin>(window))) ListMemories();
    return true;
}

bool cTSWinProcPanelMemories::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == cTSWinProcMemoryThumbnail::kMemoryClicked) {
        ShowDescription(message->param2);
        return true;
    }
    if (message->param1 != kButtonClicked) return false;
    if (message->param2 != kMementosButton) return cTSWinProcGrid::OnCommand(window, message);
    mMementos = new cTSWinProcVacationCollection;
    mMementos->ShowModal();
    return true;
}

// ---- the cells -------------------------------------------------------------------------------------------------------

cRZAutoRefCount<cITSWinProcMemoryThumbnail> cTSWinProcPanelMemories::ThumbnailOf(const GridCell &cell)
{
    cRZAutoRefCount<cITSWinProcMemoryThumbnail> thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(cITSWinProcMemoryThumbnail::kIid, thumbnail.AsPPVoid());
    return thumbnail;
}

bool cTSWinProcPanelMemories::CreateCell(ifaces::cIGZWin *window, GridCell *cell)
{
    const cRZAutoRefCount<cITSWinProcMemoryThumbnail> thumbnail(new cTSWinProcMemoryThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(kWinProcIid, procedure.AsPPVoid()) ||
        !LoadUIScript(kCellScript, As<cIGZUnknown>(window), procedure.Get(), nullptr, true))
        return false;
    cell->mWindow = As<ifaces::cIGZWin>(thumbnail->GetWindow());
    thumbnail->QueryInterface(kUnknownIid, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

bool cTSWinProcPanelMemories::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mMemories.size()) return false;
    const cRZAutoRefCount<cITSWinProcMemoryThumbnail> thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    thumbnail->SetMemory(mMemories[index].Get());
    thumbnail->SetIndex(index);
    thumbnail->SetSelected(index == mSelected);
    return true;
}

void cTSWinProcPanelMemories::HideCell(GridCell *cell)
{
    if (cell->mWindow) As<cIGZWin>(cell->mWindow.Get())->Hide();
    if (const auto thumbnail = ThumbnailOf(*cell)) thumbnail->SetMemory(nullptr);
}

void cTSWinProcPanelMemories::ListMemories()
{
    const size_t oldCount = mMemories.size();
    mMemories.clear();
    cITSGlobals *const globals = TSGlobals();
    auto *const bridge = globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
    const cRZAutoRefCount<cITSPerson> person(bridge ? bridge->GetSelectedPerson() : nullptr);
    if (person && globals->GetMemorySimulator()) {
        const cRZAutoRefCount<cIGZUnknownList> memories(new cRZUnknownList);
        if (static_cast<cITSMemorySimulator *>(globals->GetMemorySimulator())->GetMemories(person.Get(), memories.Get())) {
            for (uint32_t i = 0; i < memories->Size(); ++i) {
                cRZAutoRefCount<cITSMemoryInstance> memory;
                if (memories->GetItem(i, cITSMemoryInstance::kIid, memory.AsPPVoid())) mMemories.push_back(memory);
            }
        }
    }
    if (mVisibleCellCount != 0 && mMemories.size() == oldCount) {
        SetPage(mCurrentPage);
    } else {
        HideDescription();
        UpdateLayout();
    }
}

// ---- the callout -----------------------------------------------------------------------------------------------------

bool cTSWinProcPanelMemories::EnsureDescription()
{
    if (mDescription) return true;
    mDescription = new cTSWinProcMemoryDescription;
    if (!mDescription->AsPopup()->LoadWindow()) mDescription = nullptr;
    return static_cast<bool>(mDescription);
}

void cTSWinProcPanelMemories::ShowDescription(uint32_t index)
{
    if (!mWindow || index >= mMemories.size()) return;
    cITSMemoryInstance *const memory = mMemories[index].Get();
    if (!memory) {
        if (mDescription) mDescription->AsPopup()->Hide();
        return;
    }
    if (!EnsureDescription()) return;
    mSelected = index;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->SetSelected(thumbnail->GetIndex() == index);
    }
    PlaceDescription();
    mDescription->SetMemory(memory);
    mDescription->AsPopup()->SetParentWindow(As<cIGZUnknown>(mWindow.Get()));
    mDescription->AsPopup()->Show();
}

// Below the header and clear of the thumbnails.
void cTSWinProcPanelMemories::PlaceDescription()
{
    cITSWinProcPopup *const popup = mDescription->AsPopup();
    ifaces::cIGZWin *const thumbnails = mThumbArea[mExpanded].Get();
    ifaces::cIGZWin *const header = mHeaderWin[mExpanded].Get();
    if (header && thumbnails) {
        popup->SetAnchorPosition(thumbnails->GetScreenAreaPtr()[0], header->GetScreenAreaPtr()[3], thumbnails->GetWidth());
    }
    popup->SetAvoidRect((thumbnails ? thumbnails : mWindow.Get())->GetScreenAreaPtr());
}

void cTSWinProcPanelMemories::HideDescription()
{
    if (!mDescription) return;
    mDescription->AsPopup()->Hide();
    mSelected = kNoMemory;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->SetSelected(false);
    }
}

// ---- the user control panel's side -----------------------------------------------------------------------------------

void cTSWinProcPanelMemories::UnidentifiedPanel4()
{
    HideDescription();
    ListMemories();
}

RZUnknownSlot *cTSWinProcPanelMemories::SetSecond(void *window)
{
    mWindow = static_cast<ifaces::cIGZWin *>(window);
    return nullptr; // the caller ignores it
}

void cTSWinProcPanelMemories::SetShown(bool shown)
{
    if (mWindow) {
        if (shown) As<cIGZWin>(mWindow.Get())->SetVisible(1);
        else As<cIGZWin>(mWindow.Get())->Hide();
    }
    if (shown) UnidentifiedPanel4();
}

bool cTSWinProcPanelMemories::IsShown() { return mWindow && As<cIGZWin>(mWindow.Get())->IsVisible(); }

void cTSWinProcPanelMemories::SetWantsShown(uint32_t look)
{
    if (!mWindow) return;
    SetChildFlagNotify(mWindow.Get(), kWantsShownFrameA, look, 0);
    SetChildFlagNotify(mWindow.Get(), kWantsHiddenFrameA, look ^ 1, 0);
    SetChildFlagNotify(mWindow.Get(), kWantsShownFrameB, look, 0);
    SetChildFlagNotify(mWindow.Get(), kWantsHiddenFrameB, look ^ 1, 0);
}
