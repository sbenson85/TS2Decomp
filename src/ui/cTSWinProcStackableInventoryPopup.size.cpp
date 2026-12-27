// cTSWinProcStackableInventoryPopup (src/ui/cTSWinProcStackableInventoryPopup.h).
#include "ui/cTSWinProcStackableInventoryPopup.h"

#include "game/vtable.h"
#include "gz/cGZClipboardManagerClipboard.h" // AcquireMessageServer
#include "gz/cGZMessageServer.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/Singleton_20ddfb.h" // ScopedRef
#include "ts/cTSInventory.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/GZWinHelpers.h" // GZWinTooltipRequest
#include "ui/ObjectCallout.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSToolTipManager.h"
#include "ui/cTSWinProcInventory.h" // kCommandItemSelected

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcStackableInventoryPopup_vftable=??_7cTSWinProcStackableInventoryPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcStackableInventoryPopup_popup_vftable=??_7cTSWinProcStackableInventoryPopup@@6BcITSWinProcPopup@@@")

namespace {

constexpr uint32_t kWindowIid = 0x22ba0121;

void HideAllTooltips()
{
    GZWinTooltipRequest request;
    ScopedRef server{};
    AcquireMessageServer(&server);
    cGZMessage message{cTSToolTipManager::kMsgHideAll, reinterpret_cast<uintptr_t>(&request), nullptr, 0};
    static_cast<cIGZMessageServer *>(server.mObject)->MessageSend(&message);
    server.ReleaseObject();
}

} // namespace

cTSWinProcStackableInventoryPopup::cTSWinProcStackableInventoryPopup(uint32_t scriptInstance)
    : mScriptInstance(scriptInstance)
{
}

cTSWinProcStackableInventoryPopup::~cTSWinProcStackableInventoryPopup() noexcept {}

bool cTSWinProcStackableInventoryPopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcStackableInventoryPopup::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != cTSWinProcGrid::kMsgSelectionChanged) return cRZWinProc4::DoWinProcMessage(window, message);
    SelectItem(message->param1);
    return true;
}

bool cTSWinProcStackableInventoryPopup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    mMinHeight = Window()->GetHeight();
    cRZAutoRefCount<cIGZWinGen> gridWindow;
    if (Window()->GetChildInterfaceRecursive(kGridWindow, cIGZWinGen::kIID, gridWindow.AsPPVoid())) {
        mGrid = new cTSWinProcInventoryGrid(true);
        mGrid->AttachToWindow(As<ifaces::cIGZWinGen>(gridWindow.Get()), 0);
    }
    return true;
}

bool cTSWinProcStackableInventoryPopup::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    ForgetObject();
    mManager = nullptr;
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

void cTSWinProcStackableInventoryPopup::ForgetObject()
{
    mProduct.Assign(nullptr);
    mObject = nullptr;
    mObjectInfo = nullptr;
}

// The stack is a copy (0x784edc), so what happens to the panel's doesn't change what is shown.
void cTSWinProcStackableInventoryPopup::SetStack(cTSInventoryManager *manager, InventoryGroup *stack)
{
    mManager = manager;
    mStack = *stack;
    mGrid->SetManager(manager);
}

void cTSWinProcStackableInventoryPopup::OnBeforeShow()
{
    FillGrid();
    mGrid->SetItemSelected(static_cast<uint32_t>(mStack.GetCount() - 1), true, false, true);
    cRZAutoRefCount<ifaces::cIGZWin> gridWindow;
    Window()->GetChildInterface(kGridWindow, kWindowIid, gridWindow.AsPPVoid());
    UnionAvoidRect(gridWindow->GetScreenAreaPtr());

    mObject = mManager->LoadObject(static_cast<int16_t>(mStack.GetLast()));
    if (!mObject) return;
    HideAllTooltips();
    mObjectInfo = mObject->GetObjectInfo();
    DescribeObject();
}

void cTSWinProcStackableInventoryPopup::FillGrid()
{
    mGrid->ResetAndRefresh(false);
    for (const int32_t token : mStack.mTokens) mGrid->AddToken(static_cast<int16_t>(token), false);
    mGrid->UpdateLayout();
}

void cTSWinProcStackableInventoryPopup::SelectItem(uint32_t index)
{
    // DEVIATION(ub-fix): 0x7852cf lets the index one past the last item through and reads behind the stack's tokens.
    if (index >= mStack.mTokens.size()) return;
    mObject = mManager->LoadObject(static_cast<int16_t>(mStack.mTokens[index]));
    if (!mObject) return;
    DescribeObject();
    auto *const parent = static_cast<ifaces::cIGZWin *>(mParentWindow.mObject);
    PostWindowMessageWords(static_cast<cIGZWin *>(parent->GetParent()), WindowMessage::kCommand,
                           cTSWinProcInventory::kCommandItemSelected, static_cast<int16_t>(mObject->GetObjectId()), true);
}

void cTSWinProcStackableInventoryPopup::DescribeObject()
{
    if (mObject->GetObjectInfo()) {
        mObject->GetNameInto(&mName, false);
        mObject->GetDescriptionInto(&mDescription, true);
    }
    const ObjectCallout callout(Window(), static_cast<ifaces::cIGZWin *>(mPointerWindow.mObject));
    int32_t bottom = callout.ShowTexts(mName, mDescription, mObject.Get(), mObjectInfo.Get());
    if (mGrid) bottom = PlaceGrid(bottom);
    Window()->SetHeight(std::max(callout.GetHeightFor(bottom), mMinHeight));
    UpdateLayout();
    callout.ShowPicture(mObject.Get());
    callout.CenterPictureFrame();
}

// The answer is where the grid ends.
int32_t cTSWinProcStackableInventoryPopup::PlaceGrid(int32_t top) const
{
    cRZAutoRefCount<cIGZWinGen> gridWindow;
    if (!Window()->GetChildInterfaceRecursive(kGridWindow, cIGZWinGen::kIID, gridWindow.AsPPVoid())) return top;
    auto *const window = As<ifaces::cIGZWin>(gridWindow->GetWindow());
    window->MoveTo(window->GetLeft(), top);
    return window->GetBottom();
}
