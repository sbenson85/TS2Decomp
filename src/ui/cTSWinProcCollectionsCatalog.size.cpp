// cTSWinProcCollectionsCatalog (src/ui/cTSWinProcCollectionsCatalog.h). Built /O1 as the game's.
#include "ui/cTSWinProcCollectionsCatalog.h"

#include "cas/CASFragmentFilters.h" // cTSBinFilterBase
#include "game/vtable.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cITSWinProcSelectCollectionDialog.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICommandManager.h" // IsWindowVisibleInHierarchy
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcCollectionThumbnail.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcCollectionsCatalog_Constructor=??0cTSWinProcCollectionsCatalog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCollectionsCatalog_Destructor=??1cTSWinProcCollectionsCatalog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionsCatalog_vftable=??_7cTSWinProcCollectionsCatalog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionsCatalog_grid_vftable=??_7cTSWinProcCollectionsCatalog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionsCatalog_msgtarget_vftable=??_7cTSWinProcCollectionsCatalog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionsCatalog_catalog_vftable=??_7cTSWinProcCollectionsCatalog@@6BcITSWinProcCollectionsCatalog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionsCatalog_msgtarget2_vftable=??_7cTSWinProcCollectionsCatalog@@6BcIGZMessageTarget2@@@")

using nTSCASCore::cITSBinInfo;

namespace {

constexpr uint32_t kFlagEnabled = 0x2; // cIGZWin::SetFlag

// The question before a collection is deleted.
constexpr uint16_t kTextTable = 0xaa;
constexpr uint16_t kDeleteTitle = 8;
constexpr uint16_t kDeleteQuestion = 0xb;
constexpr uint32_t kTextGroup = 0x7fa7dc7c;
constexpr uint32_t kDialogYesNo = 3;
constexpr uint32_t kDialogYes = 0x5301814c;

cITSUICollectionsSupport *CollectionsSupport()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUICollectionsSupport *>(services->GetService7()) : nullptr;
}

cITSUIDialogService *Dialogs()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUIDialogService *>(services->GetService2()) : nullptr;
}

bool IsForLotsOnly(uint32_t types) { return (types & nTSCASCore::kBinLotCollection) == types; }

bool IsNone(const CollectionItemId &item) { return !item.mProductType && !item.mSubType && !item.mId && !item.mReserved; }

bool operator==(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

cRZAutoRefCount<cTSWinProcCollectionThumbnail> ThumbnailOf(const cTSWinProcGrid::GridCell &cell)
{
    cRZAutoRefCount<cTSWinProcCollectionThumbnail> thumbnail;
    if (cell.mWinProc) cell.mWinProc->QueryInterface(cTSWinProcCollectionThumbnail::kIID, thumbnail.AsPPVoid());
    return thumbnail;
}

// The collections of some types (0 for every type) that the player may see.
class cTSCollectionBinFilter : public nTSCASCore::cTSBinFilterBase {
public:
    cTSCollectionBinFilter(bool showsHidden, uint32_t types) : mShowsHidden(showsHidden), mTypes(types) {}

    bool Accept(cIGZUnknown *object) override // slot 3, 0x777667
    {
        // UNKNOWN: what keeps a bin out with the flags 1 and 4 (0x777667)
        constexpr uint32_t kUnidentifiedFlags5 = 0x5;
        constexpr uint32_t kVisibleFlag = 0x2;

        auto *const bin = static_cast<cITSBinInfo *>(object);
        if (!bin) return false;
        const uint32_t type = bin->GetTypeMask();
        if (mTypes != 0 && (mTypes & type) == 0) return false;
        const uint32_t flags = bin->GetFlags();
        if (flags & kUnidentifiedFlags5) return false;
        return (flags & kVisibleFlag) || mShowsHidden || type == nTSCASCore::kBinCollection;
    }

    bool mShowsHidden; // +0x08
    uint32_t mTypes;   // +0x0c
};
static_assert(sizeof(cTSCollectionBinFilter) == 0x10, "size");

// The collections of lots, residential and community.
class cTSLotCollectionBinFilter : public nTSCASCore::cTSBinFilterBase {
public:
    bool Accept(cIGZUnknown *object) override // slot 3, 0x7776b1
    {
        auto *const bin = static_cast<cITSBinInfo *>(object);
        return bin && (bin->GetTypeMask() & nTSCASCore::kBinLotCollection);
    }
};
static_assert(sizeof(cTSLotCollectionBinFilter) == 8, "size");

} // namespace

cTSWinProcCollectionsCatalog::cTSWinProcCollectionsCatalog()
{
    SetThumbnailMargins(2, 2);
    SetResizable(false);
    SetThumbnailScript(kThumbnailScript);
    mMessageIds.insert(cTSUICollectionsSupport::kMsgCollectionCreated);
    mMessageIds.insert(cTSUICollectionsSupport::kMsgCollectionDeleted);
    mMessageIds.insert(kMsgEditCollection);
}

cTSWinProcCollectionsCatalog::~cTSWinProcCollectionsCatalog() noexcept {}

bool cTSWinProcCollectionsCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcCollectionsCatalog::kIID) return cTSWinProcGrid2::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcCollectionsCatalog *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcCollectionsCatalog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    for (uint32_t &rows : mRows) rows = mGridRows;
    for (uint32_t &cells : mMaxCells) cells = mGridRows * mGridColumns;
    if (!cTSWinProcGrid2::OnGenMessage5(window, message)) return false;
    mMessageIds.AddNotifications(this, nullptr);
    mDeleteButton = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromID(kDeleteButton));
    mEditButton = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromID(kEditButton));
    return true;
}

bool cTSWinProcCollectionsCatalog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mDeleteButton = nullptr;
    mEditButton = nullptr;
    return cTSWinProcGrid2::OnGenMessage6(window, message);
}

bool cTSWinProcCollectionsCatalog::DoMessage(void *object)
{
    auto *const message = static_cast<cIGZUnknown *>(object);
    if (!IsWindowVisibleInHierarchy(As<cIGZWin>(mWindow.Get())) || !message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!message->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMsgEditCollection:
        EditSelected();
        return true;
    case cTSUICollectionsSupport::kMsgCollectionCreated:
    case cTSUICollectionsSupport::kMsgCollectionDeleted:
        if (standard->GetData1() & mTypeMask) Refresh();
        return true;
    default:
        return false;
    }
}

void cTSWinProcCollectionsCatalog::NotifyParent()
{
    // The manager sends it to the window that the grid's window has as its user data.
    As<ifaces::cIGZWinMgr>(mWindow->GetWinMgr())
        ->SendWinMessage(As<cIGZWin>(reinterpret_cast<void *>(mWindow->GetUserData())), WindowMessage::kCommand,
                         kSelectionChanged, 0, 0);
}

void cTSWinProcCollectionsCatalog::UpdateButtons()
{
    const bool hasSelection = !mSelectedIds.empty();
    if (mDeleteButton) mDeleteButton->SetFlag(kFlagEnabled, hasSelection);
    if (mEditButton) mEditButton->SetFlag(kFlagEnabled, hasSelection);
}

// ---- the grid --------------------------------------------------------------------------------------------------------

cTSWinProcGridThumbnail *cTSWinProcCollectionsCatalog::CreateThumbnail() { return new cTSWinProcCollectionThumbnail; }

bool cTSWinProcCollectionsCatalog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mCollections.size()) return false;
    const auto thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    cITSBinInfo *const collection = CollectionAt(index);
    thumbnail->SetCollection(collection, index);
    if (IsNone(mItem)) thumbnail->SetEnabled(true);
    else if (cITSUICollectionsSupport *const support = CollectionsSupport())
        thumbnail->SetEnabled(!support->CollectionHasItem(collection, &mItem));
    return true;
}

void cTSWinProcCollectionsCatalog::HideCell(GridCell *cell)
{
    if (cell->mWindow) cell->mWindow->Hide();
    if (const auto thumbnail = ThumbnailOf(*cell)) thumbnail->Clear();
}

bool cTSWinProcCollectionsCatalog::OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message)
{
    // The first two stay pressed while their dialog runs.
    switch (message->param2) {
    case kNewButton:
        FindChildAndSetEnabled(mWindow.Get(), kNewButton, true);
        CreateCollection();
        FindChildAndSetEnabled(mWindow.Get(), kNewButton, false);
        return true;
    case kDeleteButton:
        FindChildAndSetEnabled(mWindow.Get(), kDeleteButton, true);
        DeleteSelected();
        FindChildAndSetEnabled(mWindow.Get(), kDeleteButton, false);
        return true;
    case kSortButton:
        SortLotCollections();
        return true;
    case kEditButton:
        EditSelected();
        return true;
    default:
        return cTSWinProcGrid2::OnGridCommand(window, message);
    }
}

bool cTSWinProcCollectionsCatalog::OnItemSelected(ifaces::cIGZWin *window, const WindowMessage *message)
{
    if (cTSWinProcGrid2::OnItemSelected(window, message)) {
        UpdateButtons();
        if (mWindow) NotifyParent();
    }
    return false;
}

// ---- the settings ----------------------------------------------------------------------------------------------------

void cTSWinProcCollectionsCatalog::SetGridSize(uint32_t rows, uint32_t columns)
{
    mGridRows = rows;
    mGridColumns = columns;
}

void cTSWinProcCollectionsCatalog::SetResizable(bool resizable)
{
    SetFlags(kFlagAllowHorizontalResizing | kFlagAllowVerticalResizing, resizable);
}

void cTSWinProcCollectionsCatalog::SetThumbnailMargins(int32_t x, int32_t y)
{
    for (int32_t &margin : mThumbMarginX) margin = x;
    for (int32_t &margin : mThumbMarginY) margin = y;
}

// ---- the selection ---------------------------------------------------------------------------------------------------

cITSBinInfo *cTSWinProcCollectionsCatalog::CollectionAt(uint32_t index) const
{
    return index < mCollections.size() ? static_cast<cITSBinInfo *>(mCollections[index].Get()) : nullptr;
}

cITSBinInfo *cTSWinProcCollectionsCatalog::SelectedCollection() const { return CollectionAt(GetFirstSelectedId()); }

uint32_t cTSWinProcCollectionsCatalog::GetSelectedTypeMask()
{
    cITSBinInfo *const collection = SelectedCollection();
    return collection ? collection->GetTypeMask() : 0;
}

uint32_t cTSWinProcCollectionsCatalog::FindCollection(const cGZPersistResourceKey &key) const
{
    for (uint32_t i = 0; i < mCollections.size(); ++i)
        if (CollectionAt(i)->GetKey() == key) return i;
    return kNone;
}

void cTSWinProcCollectionsCatalog::Select(uint32_t index, bool notify)
{
    if (index < mCollections.size()) SetItemSelected(index, true, false, true);
    else ClearSelection();
    UpdateButtons();
    if (mWindow && notify) NotifyParent();
}

void cTSWinProcCollectionsCatalog::SelectCollection(const cGZPersistResourceKey &key)
{
    const uint32_t index = FindCollection(key);
    if (index != kNone) SetItemSelected(index, true, false, true);
}

void cTSWinProcCollectionsCatalog::SelectFirstWithoutItem(bool notify)
{
    uint32_t index = 0;
    if (!IsNone(mItem)) {
        cITSUICollectionsSupport *const support = CollectionsSupport();
        if (!support) return;
        const auto found = std::ranges::find_if(mCollections, [&](const nTSCASCore::BinRef &collection) {
            return !support->CollectionHasItem(collection.Get(), &mItem);
        });
        index = found != mCollections.end() ? static_cast<uint32_t>(found - mCollections.begin()) : kNone;
    }
    Select(index, notify);
}

// Lists the collections again and keeps the selected one selected; the parent is told when it is gone.
void cTSWinProcCollectionsCatalog::Refresh()
{
    cGZPersistResourceKey selected = {};
    if (cITSBinInfo *const collection = SelectedCollection()) selected = collection->GetKey();
    bool selectionChanged = !mSelectedIds.empty();
    mCollections.clear();
    ClearSelection();

    if (cITSUICollectionsSupport *const support = CollectionsSupport()) {
        cTSCollectionBinFilter filter(mShowsHidden, mTypeMask);
        if (support->GetCollectionsOfType(&mCollections, &filter, false)) {
            const uint32_t index = FindCollection(selected);
            if (index != kNone) SetItemSelected(index, true, false, true);
            selectionChanged = index == kNone;
        }
    }

    UpdateButtons();
    if (mSelectedIds.empty()) mCurrentPage = 0;
    else if (mVisibleCellCount != 0) mCurrentPage = GetFirstSelectedId() / mVisibleCellCount;
    UpdateLayout();
    UpdateButtons();
    if (selectionChanged) NotifyParent();
}

// ---- the buttons -----------------------------------------------------------------------------------------------------

void cTSWinProcCollectionsCatalog::CreateCollection()
{
    cITSUIDialogService *const dialogs = Dialogs();
    cITSUICollectionsSupport *const support = CollectionsSupport();
    if (!dialogs || !support) return;

    const bool forLots = IsForLotsOnly(mTypeMask);
    const cRZAutoRefCount<cITSWinProcCollectionDialog> dialog(dialogs->GetCollectionDialog(forLots));
    if (!dialog) return;
    dialog->SetTypeMask(mTypeMask);
    if (!dialog->Run()) return;

    cRZString name;
    cGZPersistResourceKey icon = {};
    if (!dialog->GetName(&name) || !dialog->GetIconKey(&icon)) return;
    cIGZUnknown *collection;
    if (!support->CreateCollection(&name, &icon, forLots ? dialog->GetTypeMask() : mTypeMask, &collection)) return;
    Refresh();
    SelectCollection(static_cast<cITSBinInfo *>(collection)->GetKey());
    NotifyParent();
}

void cTSWinProcCollectionsCatalog::DeleteSelected()
{
    const uint32_t index = GetFirstSelectedId();
    if (index >= mCollections.size()) return;
    if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) {
        const vacation_ui::TableText title(kTextTable, kDeleteTitle, kTextGroup);
        const vacation_ui::TableText question(kTextTable, kDeleteQuestion, kTextGroup);
        const uint32_t answer = toolbar->ShowDialog(&question.mString, &title.mString, kDialogYesNo, 0, nullptr);
        if (answer == kDialogYes) {
            if (cITSBinInfo *const collection = CollectionAt(index)) {
                if (cITSUICollectionsSupport *const support = CollectionsSupport()) support->DeleteCollection(collection);
            }
        }
    }
    UpdateButtons();
}

void cTSWinProcCollectionsCatalog::EditSelected()
{
    cITSBinInfo *const collection = SelectedCollection();
    cITSUIDialogService *const dialogs = Dialogs();
    if (!collection || !dialogs) return;

    const bool forLots = IsForLotsOnly(collection->GetTypeMask());
    const cRZAutoRefCount<cITSWinProcCollectionDialog> dialog(dialogs->GetCollectionDialog(forLots));
    if (!dialog) return;
    dialog->SetCollection(collection);
    if (!dialog->Run()) return;
    cITSUICollectionsSupport *const support = CollectionsSupport();
    if (!support) return;

    bool changed = false;
    cRZString name;
    if (dialog->GetName(&name)) changed |= support->SetCollectionName(collection, &name);
    cGZPersistResourceKey icon = {};
    if (dialog->GetIconKey(&icon)) changed |= support->SetCollectionIconKey(collection, &icon);
    if (forLots) changed |= support->SetCollectionFlags(collection, dialog->GetTypeMask());
    if (changed) UpdateLayout();
}

void cTSWinProcCollectionsCatalog::SortLotCollections()
{
    cITSUIDialogService *const dialogs = Dialogs();
    const cRZAutoRefCount<cITSWinProcCollectionsSortDialog> dialog(dialogs ? dialogs->GetCollectionsSortDialog() : nullptr);
    if (dialog) {
        dialog->Reset();
        dialog->SetFilter(new cTSLotCollectionBinFilter);
        if (cITSBinInfo *const collection = SelectedCollection()) {
            const cGZPersistResourceKey key = collection->GetKey();
            dialog->SelectCollection(&key);
        }
        dialog->Run();
    }
    Refresh();
    UpdateLayout();
}
