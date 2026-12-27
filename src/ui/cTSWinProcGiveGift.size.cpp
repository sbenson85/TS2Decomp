// cTSWinProcGiveGift (src/ui/cTSWinProcGiveGift.h). Built /O1 as the game's.
#include "ui/cTSWinProcGiveGift.h"

#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/TreeSim.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ui/ChildWindows.h" // AttachChildWinProc
#include "ui/InventoryItemParts.h"
#include "ui/StandaloneDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h" // ui_image::ApplyAlphaMask
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcGiveGift_Constructor=??0cTSWinProcGiveGift@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcGiveGift_Destructor=??1cTSWinProcGiveGift@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveGift_vftable=??_7cTSWinProcGiveGift@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveGift_face_vftable=??_7cTSWinProcGiveGift@@6BcITSWinProcGiveGift@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveGift_object_dialog_vftable=??_7cTSWinProcGiveGift@@6BcITSObjectDialog@@@")

namespace {

constexpr uint32_t kTreeOwnerData = 0x50; // the giver's person data: the object whose tree answers for the receiver
constexpr uint32_t kTakeGiftsTree = 0x1004; // Param 0: what the gifts are worth
constexpr uint32_t kTreeParams = 4;
constexpr uint16_t kTokenTaken = 4; // cITSInventory::PurgeMarkedTokens deletes it

cRZAutoRefCount<cITSPerson> PersonOf(cITSObject *sim)
{
    cRZAutoRefCount<cITSPerson> person;
    sim->QueryInterface(cITSPerson::kIid, person.AsPPVoid());
    return person;
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cITSWinProcGiveGift *__cdecl cTSWinProcGiveGift::Create() { return new cTSWinProcGiveGift; }

cTSWinProcGiveGift::cTSWinProcGiveGift() {}

cTSWinProcGiveGift::~cTSWinProcGiveGift() noexcept {}

bool cTSWinProcGiveGift::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else if (riid == cITSWinProcGiveGift::kIID) {
        *ppv = static_cast<cITSWinProcGiveGift *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcGiveGift::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown && message->param1 == standalone_dialog::kKeyEscape) return CancelGift();
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcGiveGift::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kCancelButton, cIGZWinBtn::kIID, mCancelBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kAddButton, cIGZWinBtn::kIID, mAddBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kRemoveButton, cIGZWinBtn::kIID, mRemoveBtn.AsPPVoid());
    CreateGrid(kInventoryGrid, mInventory);
    CreateGrid(kGiftsGrid, mGifts);
    return true;
}

void cTSWinProcGiveGift::CreateGrid(uint32_t window, cRZAutoRefCount<cITSWinProcGiveGiftCatalog> &grid)
{
    grid = new cTSWinProcGiveGiftCatalog(this);
    AttachChildWinProc(As<cIGZWin>(mWindow.Get()), window, grid.Get());
}

bool cTSWinProcGiveGift::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mAcceptBtn = nullptr;
    mCancelBtn = nullptr;
    mInventory = nullptr;
    mGifts = nullptr;
    return true;
}

bool cTSWinProcGiveGift::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return message->param1 == static_cast<int32_t>(standalone_dialog::kCommandButtonClick) &&
           OnButtonClick(window, message);
}

bool cTSWinProcGiveGift::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return true;
    switch (message->param2) {
    case kAddButton: MoveSelected(*mInventory.Get(), *mGifts.Get()); return true;
    case kRemoveButton: MoveSelected(*mGifts.Get(), *mInventory.Get()); return true;
    case kAcceptButton: return GiveGifts();
    case kCancelButton: return CancelGift();
    default: return true;
    }
}

void cTSWinProcGiveGift::MoveSelected(cITSWinProcGiveGiftCatalog &from, cITSWinProcGiveGiftCatalog &to)
{
    const cRZAutoRefCount<cITSInventoryToken> token(from.GetSelectedToken());
    const cRZAutoRefCount<cITSObject> object(from.GetSelectedObject());
    if (!token || !object) return;
    to.AddItem(token.Get(), object.Get());
    from.RemoveItem(token.Get());
    to.UpdateLayout();
    from.UpdateLayout();
    SetAcceptEnabled(mGifts->GetCount() != 0);
}

void cTSWinProcGiveGift::SetAcceptEnabled(bool enabled)
{
    mAcceptBtn->GetWindow()->SetFlag(standalone_dialog::kFlagEnabled, enabled);
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

bool cTSWinProcGiveGift::GiveGifts()
{
    if (mGifts->GetCount() <= 0) return CancelGift();
    const cRZAutoRefCount<cITSPerson> giver = PersonOf(mGiver);
    auto *const from = As<cITSInventory>(giver->GetSimInventory());
    const cRZAutoRefCount<cITSPerson> receiver = PersonOf(mReceiver);
    auto *const to = As<cITSInventory>(receiver->GetSimInventory());
    const auto value = static_cast<uint16_t>(mGifts->GetTotalValue());
    const auto treeOwnerId = static_cast<int16_t>(giver->GetPersonData(kTreeOwnerData, 1));
    if (AreGiftsTaken(treeOwnerId, value) || !mWindow) TransferGifts(from, to);
    if (!standalone_dialog::EndModal(mWindow.Get(), 1)) return false;
    mState = kCommandA;
    return true;
}

// Asks the tree of the object that the giver has with them for this.
bool cTSWinProcGiveGift::AreGiftsTaken(int16_t treeOwnerId, uint16_t value)
{
    cITSObject *const object = inventory_item::FindObject(treeOwnerId);
    uint16_t params[kTreeParams] = {value};
    const uint16_t objectId = object->GetObjectId();
    return object->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(object->GetTreeOwner()), objectId, kTakeGiftsTree, objectId,
                                          3, params, 0, 0);
}

// A gift's token goes with a copy of its properties, and leaves the giver's inventory with the purge.
void cTSWinProcGiveGift::TransferGifts(cITSInventory *from, cITSInventory *to)
{
    const int32_t count = mGifts->GetCount();
    for (int32_t i = 0; i < count; ++i) {
        cITSInventoryToken *const gift = mGifts->GetToken(i);
        const auto end = from->TokensEnd();
        int32_t index = 0;
        for (auto entry = from->TokensBegin(); entry != end; ++entry, ++index) {
            const cRZAutoRefCount<cITSInventoryToken> token(entry->Get());
            if (gift->GetObjectId() != token->GetObjectId() || gift->GetGuid() != token->GetGuid()) continue;
            to->TransferToken(from, static_cast<int16_t>(index), true, true);
            token->AddFlags(kTokenTaken);
            break;
        }
    }
    from->PurgeMarkedTokens();
}

bool cTSWinProcGiveGift::CancelGift()
{
    if (standalone_dialog::EndModal(mWindow.Get(), 0)) mState = kCommandB;
    return false;
}

bool cTSWinProcGiveGift::OnBeforeModal()
{
    ShowReceiverPortrait();
    mInventory->SetVisible(true);
    mGifts->SetVisible(true);
    mInventory->SetOpen(true, static_cast<int16_t>(mGiver->GetObjectId()), true);
    mGifts->SetOpen(true, static_cast<int16_t>(mGiver->GetObjectId()), false);
    SetAcceptEnabled(false);
    return true;
}

bool cTSWinProcGiveGift::OnAfterModal()
{
    if (mWindow) mWindow->Teardown();
    return true;
}

bool cTSWinProcGiveGift::LoadDialog()
{
    if (!mWindow) vacation_ui::LoadScriptWindow(mScriptInstance, this);
    return static_cast<bool>(mWindow);
}

// Cut to the frame's mask; the frame stays hidden without a picture.
void cTSWinProcGiveGift::ShowReceiverPortrait()
{
    if (!mWindow) return;
    const auto neighborId = static_cast<int16_t>(PersonOf(mReceiver)->GetSimRow());
    cRZAutoRefCount<cIGZWin> frame;
    if (!mWindow->GetChildInterface(kPortraitFrame, cIGZWin::kIid, frame.AsPPVoid())) return;
    frame->Hide();
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!frame->GetChildInterface(kPortraitMask, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    if (!picture->GetImage(cIGZBuffer::kIid, mask.AsPPVoid())) return;
    if (!frame->GetChildInterface(kPortrait, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;

    ScopedRef services{};
    services.AcquireUIServiceManagerRef();
    auto *const manager = static_cast<cITSUIServiceManager *>(services.mObject);
    if (auto *const thumbnails = manager ? static_cast<cITSUIThumbnailService *>(manager->GetService3()) : nullptr) {
        cRZAutoRefCount<cIGZBuffer> portrait;
        if (thumbnails->GetScaledNeighborThumbnail(neighborId, mask->GetWidth(), mask->GetHeight(), cIGZBuffer::kIid,
                                                   portrait.AsPPVoid(), true, true)) {
            ui_image::ApplyAlphaMask(mask.Get(), portrait.Get());
            picture->SetImage(As<cIGZLegacyImage>(portrait.Get()));
            frame->SetVisible(1);
        }
    }
    services.ReleaseObject();
}

// ---- cITSObjectDialog ------------------------------------------------------------------------------------------------

void cTSWinProcGiveGift::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = target;
}

void cTSWinProcGiveGift::Bind(cITSObjectHandle *object, const void *)
{
    mState = kIdle;
    if (!mTarget || !object || !TSGlobals() || !TSGlobals()->GetObjectTable()) return;
    mStackObject = inventory_item::FindObject(object->GetObjectId());
    if (!mStackObject) return;
    mGiver = inventory_item::FindObject(mStackObject->GetOwnerWord(0));
    mReceiver = inventory_item::FindObject(mStackObject->GetOwnerWord(1));
}

bool cTSWinProcGiveGift::Show()
{
    if (!LoadDialog() || !mWindow || mShowing) {
        mShowing = false;
        return false;
    }
    const bool shown = standalone_dialog::RunPaused(mWindow.Get(), [this](ifaces::cIGZWinMgr *manager) {
        mShowing = true;
        mState = kOpen;
        OnBeforeModal();
        manager->DoModal(mWindow.Get());
        OnAfterModal();
    });
    mShowing = false;
    return shown;
}

void cTSWinProcGiveGift::Accept()
{
    CancelGift();
    mState = kClosed;
}

void cTSWinProcGiveGift::MarkClosed() { mState = kClosed; }

cRZString &cTSWinProcGiveGift::GetName()
{
    static cRZString name;
    return name;
}
