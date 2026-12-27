// cTSWinProcShoppingCart (src/ui/cTSWinProcShoppingCart.h).
#include "ui/cTSWinProcShoppingCart.h"

#include "game/vtable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZString.h"
#include "simantics/TreeSim.h"
#include "simantics/cTSBehavior.h"
#include "ts/ObjectQueries.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimSystem.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcShoppingCart_vftable=??_7cTSWinProcShoppingCart@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcShoppingCart_grid_vftable=??_7cTSWinProcShoppingCart@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcShoppingCart_msgtarget_vftable=??_7cTSWinProcShoppingCart@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcShoppingCart_catalog_vftable=??_7cTSWinProcShoppingCart@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcShoppingCart_Constructor=??0cTSWinProcShoppingCart@@QAE@PAVcITSWinProcPanelRewards@@@Z")

namespace {

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr uint32_t kNoSelection = 0xffffffff;

// The tree of an object that wants to know when it is taken out of the cart: its Params are the token's properties.
constexpr char kRemovedTree[] = "CT - User Removed Item From Shopping Cart";
constexpr int16_t kRemovedTreeParams = 8;

} // namespace

cTSWinProcShoppingCart::cTSWinProcShoppingCart(cITSWinProcPanelRewards *panel) : cTSWinProcInventory(panel) {}

cTSWinProcShoppingCart::~cTSWinProcShoppingCart() noexcept {}

bool cTSWinProcShoppingCart::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcInventory::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

cITSInventory *cTSWinProcShoppingCart::GetInventory()
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetGameStateController() || !globals->GetNeighborhood()) return nullptr;
    auto *const lot = static_cast<ifaces::cITSLotInfo *>(globals->GetGameStateController()->GetNeighborhoodSubInfo());
    return As<cITSInventory>(globals->GetNeighborhood()->GetLotInventory(lot->GetLotNumber()));
}

uint16_t cTSWinProcShoppingCart::LoadItemObject(cITSPerson *person, uint32_t recordId)
{
    return person ? static_cast<uint16_t>(person->LoadFromLotInventory(static_cast<int32_t>(recordId))) : 0;
}

// ---- the grid --------------------------------------------------------------------------------------------------------

cITSObject *cTSWinProcShoppingCart::GetSelectedObject()
{
    const uint32_t index = GetFirstSelectedIndex();
    return index == kNoSelection ? nullptr : mObjects[index].Get();
}

bool cTSWinProcShoppingCart::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    if (message->param2 != kUseButton) return cTSWinProcInventory::OnGridCommand(window, message);
    if (cITSObject *const object = GetSelectedObject()) {
        const auto objectId = static_cast<int16_t>(object->GetObjectId());
        SetItemTaken(objectId, true);
        if (mHistoryPosition >= 0) { // what was undone can't be done again
            mHistory.resize(static_cast<size_t>(mHistoryPosition));
            mHistoryPosition = -1;
        }
        mHistory.push_back(objectId);
    }
    UpdateButtons();
    return true;
}

void cTSWinProcShoppingCart::UpdateButtons()
{
    if (!mWindow) return;
    UpdateTakeButton(kCollapsedControls);
    UpdateTakeButton(kExpandedControls);
}

// ORIGINAL-BUG: 0x66ebc1 the expanded controls' button has another id (0x200a, as cTSWinProcInventoryNew's 0x66ea35 knows),
// so there is none here to find and it stays as it was.
void cTSWinProcShoppingCart::UpdateTakeButton(uint32_t controls)
{
    cRZAutoRefCount<ifaces::cIGZWin> half;
    if (!mWindow->GetChildInterface(controls, kWindowIid, half.AsPPVoid())) return;
    SetWindowEnabled(half.Get(), kUseButton, !mSelectedIds.empty());
    FindChildAndSetEnabled(half.Get(), kUseButton, false);
}

// ---- opening and closing ---------------------------------------------------------------------------------------------

void cTSWinProcShoppingCart::Open()
{
    cTSWinProcInventory::Open();
    ClearHistory();
}

void cTSWinProcShoppingCart::Close()
{
    cTSWinProcInventory::Close();
    ClearHistory();
}

void cTSWinProcShoppingCart::ResetItems()
{
    ClearHistory();
    cTSWinProcInventory::ResetItems();
}

void cTSWinProcShoppingCart::LoadItems()
{
    ReleaseItems();
    ClearTakenItems();
    LoadPersonItems(GetPersonId(), false);
}

bool cTSWinProcShoppingCart::IsCartEmpty(int16_t personId) { return !LoadPersonItems(personId, true); }

bool cTSWinProcShoppingCart::LoadPersonItems(int16_t personId, bool onlyLook)
{
    if (!TSGlobals() || !TSGlobals()->GetUIBridge()) return false;
    cITSObject *const object = ObjectOf(personId);
    if (!object) return false;
    cRZAutoRefCount<cITSPerson> person;
    if (!object->QueryInterface(kPersonIid, person.AsPPVoid())) return false;
    const auto row = static_cast<uint16_t>(person->GetSimRow());
    cITSInventory *const inventory = GetInventory();
    if (!inventory) return false;

    const auto end = inventory->TokensEnd();
    for (auto entry = inventory->TokensBegin(); entry != end; ++entry) {
        const cRZAutoRefCount<cITSInventoryToken> token(entry->Get());
        if (!token) continue;
        const uint16_t flags = token->GetFlags();
        if ((flags & (kTokenHidden | kTokenTaken)) || !(flags & kTokenShown) || !(flags & kTokenInCart)) continue;
        if (static_cast<int16_t>(token->GetPropertyCount()) < 1 || token->GetProperty(0) != row) continue;
        if (onlyLook) return true;
        AppendItem(token.Get(), nullptr);
    }
    return false;
}

void cTSWinProcShoppingCart::ClearTakenItems()
{
    auto *const simSystem = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (simSystem) simSystem->PushB0();
    for (uint32_t i = 0; i < mTakenObjects.size(); ++i) {
        const cRZAutoRefCount<cITSObject> object = mTakenObjects[i];
        const cRZAutoRefCount<cITSInventoryToken> token = mTakenTokens[i];
        if (object && object->GetObjectInfo()) DeleteItemObject(object.Get(), token.Get());
    }
    mTakenObjects.clear();
    mTakenTokens.clear();
    TSGlobals()->GetObjectTable()->FlushPendingDeletes();
    if (simSystem) simSystem->PopB0();
}

void cTSWinProcShoppingCart::DeleteItemObject(cITSObject *object, cITSInventoryToken *token)
{
    if (object && token && (token->GetFlags() & kTokenTaken)) {
        cRZString treeName(kRemovedTree);
        if (const auto treeId = static_cast<uint16_t>(object->GetTreeOwner()->FindTree(&treeName, false, false))) {
            uint16_t params[kRemovedTreeParams];
            for (int16_t i = 0; i < kRemovedTreeParams; ++i) params[i] = token->GetProperty(i);
            const uint16_t objectId = object->GetObjectId();
            object->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(object->GetTreeOwner()), objectId, treeId, objectId, 3,
                                           params, 0, 0);
        }
    }
    cTSWinProcInventory::DeleteItemObject(object, token);
}

// ---- undo ------------------------------------------------------------------------------------------------------------

void cTSWinProcShoppingCart::ClearHistory()
{
    mHistoryPosition = -1;
    mHistory.clear();
}

bool cTSWinProcShoppingCart::CanUndo() { return !mHistory.empty() && mHistoryPosition != 0; }

bool cTSWinProcShoppingCart::CanRedo()
{
    return mHistoryPosition >= 0 && static_cast<uint32_t>(mHistoryPosition) < mHistory.size();
}

void cTSWinProcShoppingCart::Undo()
{
    if (!mHistory.empty()) {
        if (mHistoryPosition < 0) mHistoryPosition = static_cast<int32_t>(mHistory.size());
        if (mHistoryPosition > 0) {
            --mHistoryPosition;
            SetItemTaken(static_cast<int16_t>(mHistory[mHistoryPosition]), false);
        }
    }
    UpdateButtons();
}

void cTSWinProcShoppingCart::Redo()
{
    if (mHistoryPosition >= 0 && static_cast<uint32_t>(mHistoryPosition) < mHistory.size()) {
        const int32_t redone = mHistory[mHistoryPosition++];
        SetItemTaken(static_cast<int16_t>(redone), true);
    }
    UpdateButtons();
}
