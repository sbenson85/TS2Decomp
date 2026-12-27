// cTSWinProcGiveGiftCatalog (src/ui/cTSWinProcGiveGiftCatalog.h). Built /O1 as the game's.
#include "ui/cTSWinProcGiveGiftCatalog.h"

#include "game/vtable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h" // GetCachedSingletonC
#include "rz/cRZString.h"
#include "simantics/TreeSim.h"
#include "simantics/cTSBehavior.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimSystem.h"
#include "ui/InventoryItemParts.h"
#include "ui/RewardsCatalogParts.h"
#include "ui/StandaloneDialogParts.h"
#include "ui/UIQueries.h" // FindGlobalSimulationObject
#include "ui/cTSWinProcGiveGiftThumbnail.h"

#pragma comment(linker, "/alternatename:_cTSWinProcGiveGiftCatalog_Constructor=??0cTSWinProcGiveGiftCatalog@@QAE@PAVcITSWinProcGiveGift@@@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcGiveGiftCatalog_Destructor=??1cTSWinProcGiveGiftCatalog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveGiftCatalog_vftable=??_7cTSWinProcGiveGiftCatalog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveGiftCatalog_grid_vftable=??_7cTSWinProcGiveGiftCatalog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveGiftCatalog_msgtarget_vftable=??_7cTSWinProcGiveGiftCatalog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcGiveGiftCatalog_catalog_vftable=??_7cTSWinProcGiveGiftCatalog@@6B@")

namespace {

using Thumbnail = cITSWinProcGiveGiftThumbnail;
using rewards_catalog::ThumbnailOf;

// The tree of the global simulation object that says, for the script of an object, that it can't be given.
constexpr char kPreventTree[] = "CT - Prevent Give As Gift";
constexpr uint32_t kPreventTreeParams = 8;

// The tree of an object that wants to know when its item is deleted: Param 0 is the Sim's row, Param 1 the token's place
// in the inventory, from 1.
constexpr char kDeleteTree[] = "CT - Handle Delete For Personal Inventory";
constexpr uint32_t kDeleteTreeParams = 4;

enum TokenFlag : uint16_t {
    kTokenShown = 1,  // for the player to see
    kTokenHidden = 2, // the game's own
    kTokenTaken = 4,  // no longer in the inventory
};

bool CanBeGiven(cITSObjectSelector *definition)
{
    cITSObject *const simulation = FindGlobalSimulationObject();
    uint16_t params[kPreventTreeParams] = {};
    return !simulation->RunTreeByName(As<ifaces::TreeOwner>(definition->GetBehavior()), simulation->GetObjectId(),
                                      kPreventTree, params, 0, 0, 0);
}

// The place of the token in the inventory, from 1; 0 when it is not there.
uint16_t PlaceOf(const cITSInventoryToken *token, cITSInventory *inventory)
{
    const auto begin = inventory->TokensBegin();
    const auto end = inventory->TokensEnd();
    for (auto entry = begin; entry != end; ++entry) {
        if (entry->Get() == token) return static_cast<uint16_t>(entry - begin + 1);
    }
    return 0;
}

} // namespace

cTSWinProcGiveGiftCatalog::cTSWinProcGiveGiftCatalog(cITSWinProcGiveGift *dialog) : mDialog(dialog)
{
    SetFlags(kFlagVerticalScrollbar, true);
}

cTSWinProcGiveGiftCatalog::~cTSWinProcGiveGiftCatalog() noexcept {}

bool cTSWinProcGiveGiftCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kIID) {
        *ppv = this;
    } else if (riid == cITSWinProcGiveGiftCatalog::kIID) {
        *ppv = static_cast<cITSWinProcGiveGiftCatalog *>(this);
    } else {
        return cTSWinProcGrid::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the grid --------------------------------------------------------------------------------------------------------

bool cTSWinProcGiveGiftCatalog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    SetFlags(kFlagAllowHorizontalResizing, false);
    return cTSWinProcGrid::OnGenMessage5(window, message);
}

bool cTSWinProcGiveGiftCatalog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    ReleaseItems();
    mDialog = nullptr;
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcGiveGiftCatalog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(cTSWinProcGiveGiftThumbnail::kCommandItemClicked))
        return cTSWinProcGrid::OnCommand(window, message);
    OnItemClicked(static_cast<uint32_t>(message->param2), static_cast<uint32_t>(message->param3));
    return true;
}

void cTSWinProcGiveGiftCatalog::OnItemClicked(uint32_t index, uint32_t)
{
    if (mWindow && index < mTokens.size()) SelectItem(static_cast<int32_t>(index));
}

bool cTSWinProcGiveGiftCatalog::PopulateCell(GridCell *cell, uint32_t index)
{
    const auto thumbnail = ThumbnailOf<Thumbnail>(*cell);
    if (!thumbnail) return false;
    thumbnail->SetItemIndex(index);
    thumbnail->SetSelected(mSelected == static_cast<int32_t>(index));
    cRZString name;
    if (index < mTokens.size()) {
        const bool isNew = LoadItem(index);
        cRZString description;
        inventory_item::GetText(mTokens[index].Get(), mObjects[index].Get(), &name, &description);
        thumbnail->SetItem(mObjects[index].Get(), mTokens[index].Get(), isNew, &name);
    } else {
        thumbnail->SetItem(nullptr, nullptr, true, &name);
    }
    return true;
}

bool cTSWinProcGiveGiftCatalog::CreateCell(ifaces::cIGZWin *parent, GridCell *cell)
{
    return rewards_catalog::CreateThumbnail<cTSWinProcGiveGiftThumbnail>(parent, kThumbnailScript, cell);
}

void cTSWinProcGiveGiftCatalog::SetCellIndex(GridCell *cell, uint32_t index)
{
    rewards_catalog::SetCellIndex<Thumbnail>(*cell, index);
}

void cTSWinProcGiveGiftCatalog::HideCell(GridCell *cell)
{
    cTSWinProcGrid::HideCell(cell);
    if (const auto thumbnail = ThumbnailOf<Thumbnail>(*cell)) thumbnail->ForgetObject();
}

void cTSWinProcGiveGiftCatalog::ClearCells()
{
    const cRZString noTooltip;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailOf<Thumbnail>(mCells[i])) thumbnail->SetItem(nullptr, nullptr, true, &noTooltip);
    }
}

void cTSWinProcGiveGiftCatalog::UpdateLayout()
{
    if (mWindow) cTSWinProcGrid::UpdateLayout();
}

void cTSWinProcGiveGiftCatalog::SetVisible(bool visible)
{
    if (mWindow) mWindow->SetFlag(standalone_dialog::kFlagVisible, visible);
    if (visible) UpdateLayout();
}

void cTSWinProcGiveGiftCatalog::SelectItem(int32_t index)
{
    mSelected = index;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailOf<Thumbnail>(mCells[i]))
            thumbnail->SetSelected(static_cast<int32_t>(thumbnail->GetItemIndex()) == mSelected);
    }
}

// ---- opening and closing ---------------------------------------------------------------------------------------------

void cTSWinProcGiveGiftCatalog::SetOpen(bool open, int16_t personId, bool load)
{
    if (open == mOpen) return;
    mOpen = open;
    if (open) {
        mPersonId = personId;
        Reload(load);
    } else {
        Close();
        mPersonId = 0;
    }
}

void cTSWinProcGiveGiftCatalog::Reload(bool load)
{
    if (mWindow) {
        mSelected = -1;
        if (load) LoadItems();
    }
    UpdateLayout();
}

void cTSWinProcGiveGiftCatalog::Close()
{
    ReleaseItems();
    ClearCells();
}

cITSPerson *cTSWinProcGiveGiftCatalog::GetPerson() const
{
    cITSObject *const object = inventory_item::FindObject(mPersonId);
    cRZAutoRefCount<cITSPerson> person;
    if (object) object->QueryInterface(cITSPerson::kIid, person.AsPPVoid());
    return person.Get();
}

cITSInventory *cTSWinProcGiveGiftCatalog::GetInventory()
{
    const cRZAutoRefCount<cITSPerson> person(GetPerson());
    return person ? As<cITSInventory>(person->GetSimInventory()) : nullptr;
}

void cTSWinProcGiveGiftCatalog::LoadItems()
{
    ReleaseItems();
    if (!TSGlobals() || !TSGlobals()->GetUIBridge()) return;
    cITSInventory *const inventory = GetInventory();
    if (!inventory) return;
    const auto end = inventory->TokensEnd();
    for (auto entry = inventory->TokensBegin(); entry != end; ++entry) {
        const cRZAutoRefCount<cITSInventoryToken> token(entry->Get());
        if (!token) continue;
        auto *const definition =
            static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(token->GetGuid()));
        if (!definition || !CanBeGiven(definition)) continue;
        const uint16_t flags = token->GetFlags();
        if (!(flags & kTokenHidden) && !(flags & kTokenTaken) && (flags & kTokenShown)) AddItem(token.Get(), nullptr);
    }
}

void cTSWinProcGiveGiftCatalog::ReleaseItems()
{
    auto *const simSystem = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (simSystem) simSystem->PushB0();
    for (uint32_t i = 0; i < mObjects.size(); ++i) {
        const cRZAutoRefCount<cITSObject> object = mObjects[i];
        const cRZAutoRefCount<cITSInventoryToken> token = mTokens[i];
        if (object && object->GetObjectInfo()) DeleteItemObject(object.Get(), token.Get());
    }
    mObjects.clear();
    mTokens.clear();
    TSGlobals()->GetObjectTable()->FlushPendingDeletes();
    if (simSystem) simSystem->PopB0();
}

void cTSWinProcGiveGiftCatalog::DeleteItemObject(cITSObject *object, cITSInventoryToken *token)
{
    if (!object || object->IsAvailable()) return;
    cRZString treeName(kDeleteTree);
    const auto treeId = static_cast<uint16_t>(object->GetTreeOwner()->FindTree(&treeName, false, false));
    if (!treeId) {
        TSGlobals()->GetObjectTable()->DeleteObjectDeferred(object->GetObjectId(), true);
        return;
    }
    uint16_t params[kDeleteTreeParams] = {};
    const cRZAutoRefCount<cITSPerson> person(GetPerson());
    if (person) params[0] = person->GetSimRow();
    if (cITSInventory *const inventory = GetInventory()) params[1] = PlaceOf(token, inventory);
    const uint16_t objectId = object->GetObjectId();
    object->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(object->GetTreeOwner()), objectId, treeId, objectId, 3, params, 0, 0);
}

// ---- the items -------------------------------------------------------------------------------------------------------

bool cTSWinProcGiveGiftCatalog::LoadItem(uint32_t index)
{
    if (mObjects[index]) return false;
    const cRZAutoRefCount<cITSInventoryToken> token = mTokens[index];
    const cRZAutoRefCount<cITSPerson> person(GetPerson());
    mObjects[index] = inventory_item::MakeObject(person.Get(), token.Get());
    return true;
}

cITSInventoryToken *cTSWinProcGiveGiftCatalog::GetToken(int32_t index) { return index < 0 ? nullptr : mTokens[index].Get(); }

cITSObject *cTSWinProcGiveGiftCatalog::GetSelectedObject() { return mSelected < 0 ? nullptr : mObjects[mSelected].Get(); }

void cTSWinProcGiveGiftCatalog::AddItem(cITSInventoryToken *token, cITSObject *object)
{
    if (!token) return;
    mTokens.emplace_back(token);
    mObjects.emplace_back(object);
    for (uint32_t i = 0; i < mTokens.size(); ++i) {
        if (mTokens[i].Get() == token) LoadItem(i);
    }
}

void cTSWinProcGiveGiftCatalog::RemoveItem(cITSInventoryToken *token)
{
    for (uint32_t i = 0; i < mTokens.size(); ++i) {
        if (mTokens[i].Get() != token) continue;
        mTokens.erase(mTokens.begin() + i);
        mObjects.erase(mObjects.begin() + i);
        mSelected = -1;
    }
}

int32_t cTSWinProcGiveGiftCatalog::GetTotalValue()
{
    int32_t total = 0;
    for (const auto &object : mObjects) {
        if (object) total += object->GetDefinitionField12();
    }
    return total;
}
