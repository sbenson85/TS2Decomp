// cTSWinProcInventory (src/ui/cTSWinProcInventory.h).
#include "ui/cTSWinProcInventory.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h" // cIGZMessageServer2
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZCOM.h"
#include "rz/cRZString.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSObjectDefinition.h"
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "simantics/TreeSim.h"
#include "simantics/cTSBehavior.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSStringSet.h"
#include "ui/cTSWinProcInventoryPopup.h"
#include "ui/cTSWinProcInventoryThumbnail.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized
#include "ui/cTSWinSceneGraph.h"            // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventory_vftable=??_7cTSWinProcInventory@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventory_grid_vftable=??_7cTSWinProcInventory@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventory_msgtarget_vftable=??_7cTSWinProcInventory@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventory_catalog_vftable=??_7cTSWinProcInventory@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcInventory_Constructor=??0cTSWinProcInventory@@QAE@PAVcITSWinProcPanelRewards@@@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcInventory_Destructor=??1cTSWinProcInventory@@UAE@XZ")

namespace {

using ThumbnailRef = cRZAutoRefCount<cTSWinProcInventoryThumbnail>;

constexpr uint32_t kPopupScript = 0x49064817;
constexpr uint32_t kPopupDelay = 500; // milliseconds

// The tree of an object that wants to know when its item is deleted: Param 0 is the sim's row, Param 1 the token's place
// in the inventory, from 1.
constexpr char kDeleteTree[] = "CT - Handle Delete For Personal Inventory";
constexpr uint32_t kDeleteTreeParams = 4;

constexpr uint32_t kObjectTypeField = 9; // of an object definition
enum ObjectType : int32_t {
    kTypePerson = 2,
    kTypeSimType = 0x10,
    kTypeTemplate = 0x11,
};

// The tokens whose text is their catalogue text with a price filled in. Those of planned clothes are
// cTSWinProcClothingDialog's.
constexpr uint32_t kClothesTokenGuid = 0x1085f757;
constexpr uint32_t kPricedTokenGuid = 0x708f26ed;
enum TokenProperty : int16_t {
    kPropertyPrice = 1, // ten thousands, then units
    kPropertyCategoryIndex = 10,
    kPropertyKeys = 13, // the clothes, eight half words each
};
constexpr int32_t kPropertiesPerKey = 8;

constexpr uint32_t kCatalogTextsType = 0x43545353; // 'CTSS'
constexpr uint32_t kCatalogTextsInstance = 2000;
constexpr int32_t kCurrentLanguage = -1;
enum CatalogText : uint32_t {
    kTextDescription = 2,
    kTextName = 3, // and one for each category of clothes up to 8
};

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

bool IsGameUp() { return TSGlobals() && TSGlobals()->GetUIBridge(); }

cITSObject *FindObject(int16_t objectId)
{
    return static_cast<cITSObject *>(TSGlobals()->GetObjectTable()->FindObject(objectId));
}

bool HasId(cITSObject *item, int16_t objectId)
{
    return item && item->GetObjectInfo() && static_cast<int16_t>(item->GetObjectId()) == objectId;
}

// The cell's thumbnail, null for a cell without one.
ThumbnailRef ThumbnailOf(const cTSWinProcGrid::GridCell &cell)
{
    ThumbnailRef thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(cTSWinProcInventoryThumbnail::kIID, thumbnail.AsPPVoid());
    return thumbnail;
}

int32_t PriceOf(cITSInventoryToken *token)
{
    return static_cast<int16_t>(token->GetProperty(kPropertyPrice)) * 10000 +
           static_cast<int16_t>(token->GetProperty(kPropertyPrice + 1));
}

// The name of a number of clothes for a price, by cTSWinProcClothingDialog's category index.
uint32_t ClothesTextOf(int16_t categoryIndex)
{
    switch (categoryIndex) {
    case 2: return 6;
    case 3: return 8;
    case 4: return 4;
    case 5: return 5;
    case 11: return 7;
    default: return 3;
    }
}

cRZAutoRefCount<cITSStringSet> CatalogTextsOf(cITSInventoryToken *token)
{
    cRZAutoRefCount<cITSStringSet> texts;
    cITSPersistSystem *const persist = PersistSystem();
    if (!TSGlobals() || !TSGlobals()->GetObjectDefTable()) return texts;
    auto *const definition =
        static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(token->GetGuid()));
    if (!definition) return texts;
    const cGZPersistResourceKey key{kCatalogTextsType, definition->GetGroup(), kCatalogTextsInstance, 0};
    persist->GetResource(&key.type, cITSStringSet::kIid, texts.AsPPVoid(), 0, 0);
    return texts;
}

// Moves the object's item, once `mark` has changed its token, to the end of the other two lists. True when it was there.
template <typename Mark, typename Moved>
void MoveItem(int16_t objectId, cTSWinProcInventory::ObjectList &objects, cTSWinProcInventory::TokenList &tokens,
              cTSWinProcInventory::ObjectList &toObjects, cTSWinProcInventory::TokenList &toTokens, Mark mark, Moved moved)
{
    for (uint32_t i = 0; i < objects.size(); ++i) {
        if (!HasId(objects[i].Get(), objectId)) continue;
        if (tokens[i]) mark(tokens[i].Get());
        toTokens.push_back(tokens[i]);
        toObjects.push_back(objects[i]);
        tokens.erase(tokens.begin() + i);
        objects.erase(objects.begin() + i);
        moved();
    }
}

} // namespace

cTSWinProcInventory::cTSWinProcInventory(cITSWinProcPanelRewards *panel) : cTSWinProcInventoryPanelBase(panel) {}

cTSWinProcInventory::~cTSWinProcInventory() noexcept {}

bool cTSWinProcInventory::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcInventoryPanelBase::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

void cTSWinProcInventory::SendCommand(uint32_t command, uint32_t a, uint32_t b) const
{
    PostWindowMessageWords(static_cast<cIGZWin *>(mWindow->GetParent()), WindowMessage::kCommand, command, a, b);
}

// ---- the grid --------------------------------------------------------------------------------------------------------

bool cTSWinProcInventory::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    ResetItems();
    mTokens.clear();
    mTakenTokens.clear();
    if (mPopup) {
        mPopup->GetPopup()->DestroyWindow();
        mPopup = nullptr;
    }
    mPanel = nullptr;
    return cTSWinProcInventoryPanelBase::OnGenMessage6(window, message);
}

cTSWinProcGridThumbnail *cTSWinProcInventory::CreateThumbnail() { return new cTSWinProcInventoryThumbnail; }

bool cTSWinProcInventory::PopulateCell(GridCell *cell, uint32_t index)
{
    const ThumbnailRef thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    thumbnail->SetItemIndex(index);
    cRZString name;
    if (index < mTokens.size()) {
        const bool isNew = LoadItem(index);
        cRZString description;
        GetItemText(index, &name, &description);
        thumbnail->SetObject(mObjects[index].Get(), !IsItemLocked(index), isNew, &name);
    } else {
        thumbnail->SetObject(nullptr, true, true, &name);
    }
    return true;
}

void cTSWinProcInventory::HideCell(GridCell *cell)
{
    cTSWinProcInventoryPanelBase::HideCell(cell);
    if (const ThumbnailRef thumbnail = ThumbnailOf(*cell)) thumbnail->ForgetObject();
}

void cTSWinProcInventory::ClearCells()
{
    const cRZString noTooltip;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const ThumbnailRef thumbnail = ThumbnailOf(mCells[i])) thumbnail->SetObject(nullptr, true, true, &noTooltip);
    }
}

bool cTSWinProcInventory::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    if (message->param2 != kUseButton) return cTSWinProcInventoryPanelBase::OnGridCommand(window, message);
    if (static_cast<int32_t>(GetFirstSelectedIndex()) >= 0) {
        const cRZAutoRefCount<cRZMessage2Standard> use(new cRZMessage2Standard);
        use->SetType(kMsgUseSelectedItem);
        MessageServer()->MessagePost(use.Get(), false);
    }
    UpdateButtons();
    return true;
}

bool cTSWinProcInventory::OnItemSelected(ifaces::cIGZWin *window, const WindowMessage *message)
{
    cTSWinProcInventoryPanelBase::OnItemSelected(window, message);
    UpdateButtons();
    const uint32_t index = message->param1;
    if (!mWindow || index >= mTokens.size()) return false;

    if (!mPopup) CreatePopup();
    LoadItem(index);
    const cRZAutoRefCount<cITSObject> object = mObjects[index];
    if (!object || !object->GetObjectInfo()) return false;
    if (mPopup) ShowPopup(index);
    const bool usable = !IsItemLocked(index) && IsItemUsable(index);
    SendCommand(kCommandItemSelected, static_cast<int16_t>(object->GetObjectId()), usable);
    return false;
}

void cTSWinProcInventory::SelectItem(int32_t itemId)
{
    if (itemId < 0) {
        ClearSelection();
    } else {
        SetItemSelected(static_cast<uint32_t>(itemId), true, false, true);
    }
    UpdateButtons();
}

// ---- the callout -----------------------------------------------------------------------------------------------------

void cTSWinProcInventory::CreatePopup()
{
    mPopup = new cTSWinProcInventoryPopup(kPopupScript);
    if (!mPopup->GetPopup()->LoadWindow()) mPopup = nullptr;
}

// Beside the cell of the item under the mouse, along the bottom of the header.
void cTSWinProcInventory::ShowPopup(uint32_t index)
{
    ifaces::cIGZWin *const header = mHeaderWin[mExpanded].Get();
    ifaces::cIGZWin *const items = mThumbArea[mExpanded].Get();
    if (header && items) {
        const int32_t left = items->GetScreenAreaPtr()[0];
        const auto width = static_cast<uint32_t>(items->GetWidth());
        mPopup->GetPopup()->SetAnchorPosition(left, header->GetScreenAreaPtr()[3], width);
    }
    const uint32_t cellIndex = GetFirstSelectedIndex() % mVisibleCellCount;
    if (cellIndex >= mCells.size()) return;

    ifaces::cIGZWin *const cell = mCells[cellIndex].mWindow.Get();
    mPopup->GetPopup()->SetAvoidRect(cell->GetScreenAreaPtr());
    cRZString name;
    cRZString description;
    GetItemText(index, &name, &description);
    mPopup->SetItem(nullptr, mObjects[index].Get(), &name, &description);
    mPopup->GetPopup()->SetParentWindow(As<cIGZUnknown>(mWindow.Get()));
    mPopup->GetPopup()->RequestShow(cell, kPopupDelay);
}

// ---- opening and closing ---------------------------------------------------------------------------------------------

void cTSWinProcInventory::SetOpen(bool open, int16_t personId)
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

void cTSWinProcInventory::Open()
{
    if (mWindow) {
        if (mPopup) mPopup->GetPopup()->Hide();
        LoadItems();
    }
    UpdateLayout();
    if (mWindow && IsEmpty()) SendCommand(kCommandInventoryEmpty);
    UpdateButtons();
}

void cTSWinProcInventory::Close()
{
    if (mPopup) mPopup->GetPopup()->Hide();
    ResetItems();
    ClearCells();
    RecheckWants();
}

void cTSWinProcInventory::LoadItems()
{
    ReleaseItems();
    ClearTakenItems();
    if (!IsGameUp()) return;
    cITSInventory *const inventory = GetInventory();
    if (!inventory) return;
    const auto end = inventory->TokensEnd();
    for (auto entry = inventory->TokensBegin(); entry != end; ++entry) {
        const cRZAutoRefCount<cITSInventoryToken> token(entry->Get());
        if (!token) continue;
        const uint16_t flags = token->GetFlags();
        if (!(flags & kTokenHidden) && !(flags & kTokenTaken) && (flags & kTokenShown)) AppendItem(token.Get(), nullptr);
    }
}

void cTSWinProcInventory::ResetItems()
{
    ReleaseItems();
    ClearTakenItems();
    if (!IsGameUp()) return;
    if (cITSInventory *const inventory = GetInventory()) inventory->PurgeMarkedTokens();
}

void cTSWinProcInventory::ReleaseItems()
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

void cTSWinProcInventory::ClearTakenItems()
{
    mTakenObjects.clear();
    mTakenTokens.clear();
}

void cTSWinProcInventory::DeleteItemObject(cITSObject *object, cITSInventoryToken *token)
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
    if (cITSInventory *const inventory = GetInventory()) {
        const auto begin = inventory->TokensBegin();
        const auto end = inventory->TokensEnd();
        for (auto entry = begin; entry != end; ++entry) {
            if (entry->Get() != token) continue;
            params[1] = static_cast<uint16_t>(entry - begin + 1);
            break;
        }
    }
    const uint16_t objectId = object->GetObjectId();
    object->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(object->GetTreeOwner()), objectId, treeId, objectId, 3, params, 0, 0);
}

// ---- the items -------------------------------------------------------------------------------------------------------

bool cTSWinProcInventory::AppendItem(cITSInventoryToken *token, cITSObject *object)
{
    if (token) {
        mTokens.emplace_back(token);
        mObjects.emplace_back(object);
    }
    return false;
}

bool cTSWinProcInventory::LoadItem(uint32_t index)
{
    if (mObjects[index]) return false;
    const cRZAutoRefCount<cITSInventoryToken> token = mTokens[index];
    const auto objectId = static_cast<int16_t>(MakeItemObject(token.Get()));
    mObjects[index] = objectId ? FindObject(objectId) : nullptr;
    return true;
}

// The object as it was put into the inventory, or else a new one of the token's kind; 0 for none. A sim is never made.
uint16_t cTSWinProcInventory::MakeItemObject(cITSInventoryToken *token)
{
    const cRZAutoRefCount<cITSPerson> person(GetPerson());
    if (!person || !token) return 0;
    if (token->GetObjectId()) {
        if (const uint16_t loaded = LoadItemObject(person.Get(), token->GetObjectId())) return loaded;
    }
    auto *const definition =
        static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(token->GetGuid()));
    cITSObjectSelector *const master = definition ? definition->GetMaster() : nullptr;
    if (!master || !master->GetDefinition()) return 0;
    const int32_t type = master->GetDefinition()->GetField(kObjectTypeField);
    if (type == kTypeSimType || type == kTypeTemplate || type == kTypePerson) return 0;
    return static_cast<uint16_t>(TSGlobals()->GetObjectTable()->CreateObject(master, 0, 0, 0));
}

void cTSWinProcInventory::GetItemText(uint32_t index, cIGZString *name, cIGZString *description) const
{
    cITSInventoryToken *const token = mTokens[index].Get();
    const uint32_t guid = token ? token->GetGuid() : 0;
    if (guid == kClothesTokenGuid || guid == kPricedTokenGuid) {
        if (const auto texts = CatalogTextsOf(token)) {
            const cRZString price = *UIMakeMoneyString(PriceOf(token));
            cRZString format;
            if (guid == kClothesTokenGuid) {
                const int32_t properties = static_cast<int16_t>(token->GetPropertyCount());
                const cRZString count = *FormatIntegerLocalized((properties - kPropertyKeys) / kPropertiesPerKey);
                const auto categoryIndex = static_cast<int16_t>(token->GetProperty(kPropertyCategoryIndex));
                texts->GetStringInto(&format, ClothesTextOf(categoryIndex), kCurrentLanguage);
                name->Sprintf(format.ToChar(), count.ToChar(), price.ToChar(), "");
            } else {
                texts->GetStringInto(&format, kTextName, kCurrentLanguage);
                name->Sprintf(format.ToChar(), price.ToChar(), "", "");
            }
            texts->GetStringInto(description, kTextDescription, kCurrentLanguage);
            return;
        }
    }
    const cRZAutoRefCount<cITSObject> object = mObjects[index];
    if (!object || !object->GetObjectInfo()) return;
    object->GetNameInto(name, false);
    object->GetDescriptionInto(description, true);
}

// ---- to and from the world -------------------------------------------------------------------------------------------

void cTSWinProcInventory::ReturnObject(int16_t objectId)
{
    if (!IsGameUp()) return;
    const cRZAutoRefCount<cITSObject> object(FindObject(objectId));
    const cRZAutoRefCount<cITSPerson> person(GetPerson());
    if (!object || !person) return;

    cRZAutoRefCount<cITSInventoryToken> token = TakeBack(objectId, object.Get());
    if (!token) token = StoreObject(person.Get(), object.Get());
    if (!token) return;
    const cRZAutoRefCount<cRZMessage2Standard> returned(new cRZMessage2Standard);
    if (returned) {
        returned->SetType(kMsgItemReturned);
        MessageServer()->MessageSend(returned.Get());
    }
    object->RemoveFromContainerSlot(true, false);
}

// An object taken out of this grid becomes its item again. The item's token, null for any other object.
cRZAutoRefCount<cITSInventoryToken> cTSWinProcInventory::TakeBack(int16_t objectId, cITSObject *object)
{
    for (uint32_t i = 0; i < mTakenObjects.size(); ++i) {
        const cRZAutoRefCount<cITSObject> taken = mTakenObjects[i];
        if (!HasId(taken.Get(), objectId)) continue;
        cRZAutoRefCount<cITSInventoryToken> token = mTakenTokens[i];
        mTakenObjects.erase(mTakenObjects.begin() + i);
        mTakenTokens.erase(mTakenTokens.begin() + i);
        mTokens.push_back(token);
        mObjects.emplace_back(object);
        if (token) {
            token->ClearFlags(kTokenTaken);
            token->AddFlags(kTokenShown);
        }
        return token;
    }
    return {};
}

// Records the object with the person and puts a new token for it into the inventory; null when either is full.
cRZAutoRefCount<cITSInventoryToken> cTSWinProcInventory::StoreObject(cITSPerson *person, cITSObject *object)
{
    cRZAutoRefCount<cITSInventoryToken> token;
    auto *const inventory = As<cITSInventory>(person->GetSimInventory());
    const auto recordId = static_cast<uint32_t>(person->StoreObjectRecords(object->GetObjectId()));
    if (!recordId) return token;
    GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, token.AsPPVoid());
    token->SetGuid(static_cast<uint32_t>(object->GetObjectInfo()->GetMaster()->GetGUID()));
    token->SetFlags(kTokenShown);
    token->SetObjectId(recordId);
    if (inventory->AddToken(token.Get()) >= 0) {
        AppendItem(token.Get(), object);
    } else {
        person->DeleteObjectRecords(recordId);
        token = nullptr;
    }
    return token;
}

void cTSWinProcInventory::SetItemTaken(int16_t objectId, bool taken)
{
    const auto refresh = [this] {
        ClearSelection();
        UpdateLayout();
    };
    if (taken) {
        const auto mark = [](cITSInventoryToken *token) { token->AddFlags(kTokenTaken); };
        MoveItem(objectId, mObjects, mTokens, mTakenObjects, mTakenTokens, mark, refresh);
        if (mTokens.empty()) SendCommand(kCommandInventoryEmpty);
    } else {
        const auto mark = [](cITSInventoryToken *token) {
            token->ClearFlags(kTokenTaken);
            token->AddFlags(kTokenShown);
        };
        MoveItem(objectId, mTakenObjects, mTakenTokens, mObjects, mTokens, mark, refresh);
    }
    if (mWindow && mWindow->GetParent()) SendCommand(kCommandItemsChanged);
    UpdateButtons();
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcInventoryAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
uint32_t __fastcall Adapters::GetItemCount(Self *self) { return self->Self::GetItemCount(); }
bool __fastcall Adapters::PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
void __fastcall Adapters::HideCell(Self *self, void *, Self::GridCell *cell) { self->Self::HideCell(cell); }
bool __fastcall Adapters::OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message)
{
    return self->Self::OnGridCommand(window, message);
}
bool __fastcall Adapters::OnItemSelected(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message)
{
    return self->Self::OnItemSelected(window, message);
}
cTSWinProcGridThumbnail *__fastcall Adapters::CreateThumbnail(Self *self) { return self->Self::CreateThumbnail(); }
void __fastcall Adapters::SetOpen(Self *self, void *, bool open, int16_t personId) { self->Self::SetOpen(open, personId); }
void __fastcall Adapters::SetItemTaken(Self *self, void *, int16_t objectId, bool taken)
{
    self->Self::SetItemTaken(objectId, taken);
}
void __fastcall Adapters::DeleteItemObject(Self *self, void *, cITSObject *object, cITSInventoryToken *token)
{
    self->Self::DeleteItemObject(object, token);
}
void __fastcall Adapters::ResetItems(Self *self) { self->Self::ResetItems(); }
void __fastcall Adapters::Open(Self *self) { self->Self::Open(); }
void __fastcall Adapters::Close(Self *self) { self->Self::Close(); }
void __fastcall Adapters::ReleaseItems(Self *self) { self->Self::ReleaseItems(); }
bool __fastcall Adapters::AppendItem(Self *self, void *, cITSInventoryToken *token, cITSObject *object)
{
    return self->AppendItem(token, object);
}
