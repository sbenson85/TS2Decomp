// cTSWinProcCatalog (src/ui/cTSWinProcCatalog.h): the grid and what can be done with the product selected in it;
// cTSWinProcCatalogFill.size.cpp has what it shows. Built /O1 as the game's.
#include "ui/cTSWinProcCatalog.h"

#include "app/AppServices2.h" // AcquireTestingService
#include "game/vtable.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCustomContentSupport.h"
#include "ts/cTSCustomContentSupportProducts.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/BoolSettings.h"
#include "ui/CatalogProducts.h"
#include "ui/CustomContentService.h"
#include "ui/GridThumbnails.h"
#include "ui/NeighborhoodDialogParts.h" // UIServicesRef
#include "ui/RewardProducts.h"          // ObjectProductOf
#include "ui/VacationDialogParts.h"     // TableText
#include "ui/cITSWinProcSelectCollectionDialog.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICollectionsSupport.h"
#include "ui/cTSUICommandManager.h"      // IsWindowVisibleInHierarchy
#include "ui/cTSUICommandTargetWindow.h" // SendWindowMessageValues
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinProcCatalogThumbnail.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCatalog_vftable=??_7cTSWinProcCatalog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCatalog_grid_vftable=??_7cTSWinProcCatalog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCatalog_msgtarget_vftable=??_7cTSWinProcCatalog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCatalog_face_vftable=??_7cTSWinProcCatalog@@6BcITSWinProcCatalog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCatalog_msgtarget2_vftable=??_7cTSWinProcCatalog@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcCatalog_Constructor=??0cTSWinProcCatalog@@QAE@XZ")

using Window = ifaces::cIGZWin;
using Thumbnail = cTSWinProcCatalogThumbnail;
using vacation_ui::TableText;

namespace {

constexpr uint32_t kThumbnailScript = 0x49063002;
constexpr uint32_t kDescriptionScript = 0x49063003;
constexpr uint32_t kNeighborhoodDescriptionScript = 0x49063004;
constexpr uint32_t kDescriptionDelay = 500; // milliseconds
constexpr uint32_t kTrackImageId = 0xa9200330;
constexpr uint32_t kThumbImageId = 0xa9200335;
constexpr uint32_t kPlaceObjectTool = 0x492def1c;

// cIGZWin::SetFlag
constexpr uint32_t kFlagVisible = 1;
constexpr uint32_t kFlagEnabled = 2;

// The texts, all of one group: about the player's collections, and about custom content.
constexpr uint32_t kTextGroup = 0x7fa7dc7c;
constexpr uint16_t kCollectionTexts = 0xaa;
constexpr uint16_t kRemoveFromCollectionTitle = 1;
constexpr uint16_t kRemoveFromCollectionText = 10;
constexpr uint16_t kEmptyCollectionText = 0xc;
constexpr uint16_t kCustomContentTexts = 0x16;
constexpr uint16_t kRemoveCustomContentTitle = 0xf;
constexpr uint16_t kInUseText = 0x10;
constexpr uint16_t kRemoveCustomContentText = 0x11;

// cITSMainToolbar::ShowDialog's flags and answer.
constexpr uint32_t kYesNoDialog = 3;
constexpr uint32_t kNoticeDialog = 0x10000;
constexpr uint32_t kAnswerYes = 0x5301814c;

constexpr uint32_t kNoSelection = 0xffffffff;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cITSNeighborhood *Neighborhood() { return TSGlobals() ? TSGlobals()->GetNeighborhood() : nullptr; }

cITSUICollectionsSupport *CollectionsSupport()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUICollectionsSupport *>(services->GetService7()) : nullptr;
}

cRZAutoRefCount<Thumbnail> ThumbnailOf(const cTSWinProcGrid::GridCell &cell)
{
    return ThumbnailIn<Thumbnail>(cell, Thumbnail::kIID);
}

Window *ChildOf(const cRZAutoRefCount<Window> &parent, uint32_t id)
{
    return parent ? static_cast<Window *>(parent->GetChildWindowFromID(id)) : nullptr;
}

// Puts the callout beside the grid's items, below the header.
void SetAnchor(const cTSWinProcGrid &grid, cITSWinProcPopup *popup)
{
    Window *const header = grid.mHeaderWin[grid.mExpanded].Get();
    Window *const items = grid.mThumbArea[grid.mExpanded].Get();
    if (!header || !items) return;
    const int32_t left = items->GetScreenAreaPtr()[0];
    const auto width = static_cast<uint32_t>(items->GetWidth());
    popup->SetAnchorPosition(left, header->GetScreenAreaPtr()[3], width);
}

} // namespace

cTSWinProcCatalog::cTSWinProcCatalog()
{
    mNotificationHelp.mIds.insert(kMsgFundsChanged);
    mMessageIds.insert(kMsgLotLoaded);
    mMessageIds.insert(kMsgTurnPage);
    SetFlags(kFlagIgnoreKeyModsOnSelection, true);
}

cTSWinProcCatalog::~cTSWinProcCatalog() noexcept {}

bool cTSWinProcCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == kMessageTarget2Iid) {
        *ppv = static_cast<cIGZMessageTarget2 *>(this);
    } else if (riid == cITSWinProcCatalog::kIID) {
        *ppv = static_cast<cITSWinProcCatalog *>(this);
    } else {
        return cTSWinProcGrid::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcCatalog::OnGenMessage5(Window *window, WindowMessage *message)
{
    for (int layout = 0; layout < 2; ++layout) {
        mThumbMarginX[layout] = 4;
        mThumbMarginY[layout] = 4;
        mMaxCells[layout] = layout == 0 ? 6 : 12;
        mRows[layout] = layout == 0 ? 2 : 4;
    }
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;

    mNotificationHelp.AddNotifications(nullptr, static_cast<cIGZMessageTarget *>(this));
    mMessageIds.AddNotifications(this, nullptr);
    const GZServiceString allowCustomContent("allowCustomContent");
    ScopedRef settings;
    as2::AcquireTestingService(settings);
    if (auto *const manager = static_cast<cIGZPropertyManagerString *>(settings.mObject))
        manager->AddNotification(this, kMsgAllowCustomContent, &allowCustomContent, nullptr);
    if (cITSNeighborhood *const neighborhood = Neighborhood())
        mNeighborhoodInventory = static_cast<cITSInventory *>(neighborhood->GetStateHelperOrDelegated());
    ReadBoolSetting("allowCustomContent", &mAllowsCustomContent);
    settings.ReleaseObject();
    return true;
}

bool cTSWinProcCatalog::OnGenMessage6(Window *window, WindowMessage *message)
{
    mNotificationHelp.RemoveNotifications(nullptr, static_cast<cIGZMessageTarget *>(this));
    mMessageIds.RemoveNotifications(this, nullptr);
    ScopedRef settings;
    as2::AcquireTestingService(settings);
    if (auto *const manager = static_cast<cIGZPropertyManagerString *>(settings.mObject))
        manager->RemoveAllNotifications(this);
    if (mDescription) {
        mDescription->GetPopup()->DestroyWindow();
        mDescription = nullptr;
    }
    mLotInventory = nullptr;
    mNeighborhoodInventory = nullptr;
    mCollection = nullptr;
    mProducts.clear();
    const bool handled = cTSWinProcGrid::OnGenMessage6(window, message);
    settings.ReleaseObject();
    return handled;
}

bool cTSWinProcCatalog::OnGridCommand(Window *window, const WindowMessage *message)
{
    switch (message->param2) {
    case kRemoveFromCollectionButton: return RemoveFromCollection();
    case kSortCollectionButton: return SortCollection();
    case kRemoveCustomContentButton: return RemoveCustomContent();
    default: return cTSWinProcGrid::OnGridCommand(window, message);
    }
}

// param1 is the item, param3 the modifier keys held down (or a flag of the thumbnail's: GetItemData).
bool cTSWinProcCatalog::OnItemSelected(Window *window, const WindowMessage *message)
{
    cTSWinProcGrid::OnItemSelected(window, message);
    OnSelected(message->param1, message->param3 == 0, true);
    return false;
}

void cTSWinProcCatalog::OnSizeChanged()
{
    if (mDescription && mDescription->GetPopup()->IsShown()) {
        mDescription->GetPopup()->SetAvoidRect(mWindow->GetScreenAreaPtr());
        SetAnchor(*this, mDescription->GetPopup());
    }
    if (mWindow && mWindow->GetUserData())
        SendWindowMessageValues(reinterpret_cast<Window *>(mWindow->GetUserData()), WindowMessage::kCommand,
                                kCommandSizeChanged, 0, 0);
}

uint32_t cTSWinProcCatalog::GetScrollbarTrackImageId() { return kTrackImageId; }

uint32_t cTSWinProcCatalog::GetScrollbarThumbImageId() { return kThumbImageId; }

// The family's funds changed.
bool cTSWinProcCatalog::DoMessage(cGZMessage *message)
{
    if (message->mId != kMsgFundsChanged) return false;
    const int32_t mode = Toolbar()->PanelMode();
    if (mode != cITSMainToolbar::kBuildMode && mode != cITSMainToolbar::kBuyMode) return true;
    if (!mWindow || !mWindow->IsVisible()) return true;
    for (uint32_t i = 0; i < mVisibleCellCount; ++i) {
        if (const auto thumbnail = ThumbnailOf(mCells[i])) thumbnail->UpdateAffordable();
    }
    return true;
}

bool cTSWinProcCatalog::DoMessage(void *object)
{
    cRZAutoRefCount<cIGZMessage2Standard> message;
    if (!static_cast<cIGZUnknown *>(object)->QueryInterface(cIGZMessage2Standard::kIid, message.AsPPVoid())) return false;
    switch (message->GetType()) {
    case kMsgLotLoaded:
        if (cITSNeighborhood *const neighborhood = Neighborhood())
            mLotInventory = As<cITSInventory>(neighborhood->GetLotInventory(static_cast<int32_t>(message->GetData1())));
        return true;
    case kMsgAllowCustomContent:
        if (message->HasData2()) {
            if (const auto *const setting = static_cast<const gz::AnyBoolean *>(message->GetVoid2()))
                mAllowsCustomContent = setting->mValue != 0;
        }
        return true;
    case kMsgTurnPage:
        if (IsWindowVisibleInHierarchy(As<cIGZWin>(mWindow.Get()))) {
            if (static_cast<int32_t>(message->GetData1()) == -1) PrevPage();
            else NextPage();
        }
        return true;
    default:
        return false;
    }
}

// ---- the cells -------------------------------------------------------------------------------------------------------

bool cTSWinProcCatalog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (index >= mProducts.size()) return false;
    const auto thumbnail = ThumbnailOf(*cell);
    if (!thumbnail) return false;
    cITSProduct *const product = mProducts[index].Get();
    thumbnail->SetProduct(product, index, mIsForCommunityLot ? IsForCommunityLots(product) : IsForHomes(product));
    thumbnail->SetSelected(index == GetFirstSelectedId());
    return true;
}

bool cTSWinProcCatalog::CreateCell(Window *window, GridCell *cell)
{
    return FillCell(cell, window, kThumbnailScript, new Thumbnail);
}

void cTSWinProcCatalog::SetCellIndex(GridCell *cell, uint32_t index)
{
    if (cell->mWindow) cell->mWindow->SetID(mWindow ? (mWindow->GetID() << 8) + 1 + index : index);
    if (const auto thumbnail = ThumbnailOf(*cell)) thumbnail->mCellIndex = index;
}

void cTSWinProcCatalog::HideCell(GridCell *cell)
{
    if (cell->mWindow) cell->mWindow->Hide();
    if (const auto thumbnail = ThumbnailOf(*cell)) thumbnail->Clear();
}

// ---- the products ----------------------------------------------------------------------------------------------------

void cTSWinProcCatalog::Show()
{
    if (mWindow) mWindow->SetVisible(1);
}

void cTSWinProcCatalog::Hide()
{
    HideDescription();
    if (mWindow) mWindow->Hide();
}

bool cTSWinProcCatalog::IsVisible() { return mWindow && mWindow->IsVisible(); }

cITSProduct *cTSWinProcCatalog::GetProductAt(uint32_t index)
{
    return index < mProducts.size() ? mProducts[index].Get() : nullptr;
}

void cTSWinProcCatalog::Clear()
{
    mCollection = nullptr;
    mProducts.clear();
    Refresh();
}

void cTSWinProcCatalog::SetExpandable(bool expandable)
{
    SetExpandButtonVisible(expandable);
    if (!expandable) SetExpanded(0, true);
}

void cTSWinProcCatalog::Refresh()
{
    if (mIsFilling) return;
    mCurrentPage = 0;
    ClearSelection();
    UpdateButtons();
    if (mOverlayWin) {
        mOverlayWin->Hide();
        if (mProducts.empty() && mCollection) {
            const TableText isEmpty(kCollectionTexts, kEmptyCollectionText, kTextGroup);
            As<cIGZWin>(mOverlayWin.Get())->SetCaption(isEmpty.AsInterface());
            mOverlayWin->SetVisible(1);
        }
    }
    HideDescription();
    static_cast<cITSWinProcGrid *>(this)->UpdateLayout();
}

// A collection's products can be taken out of it, and custom content out of the game.
void cTSWinProcCatalog::UpdateButtons()
{
    const bool isCollection = static_cast<bool>(mCollection);
    bool canRemove = false;
    if (!mSelectedIds.empty()) {
        cITSProduct *const selected = isCollection ? nullptr : GetSelectedProduct();
        canRemove = isCollection || (selected && selected->SortsFirst());
    }
    for (int layout = 0; layout < 2; ++layout) {
        if (Window *const button = ChildOf(mCornerWin[layout], kRemoveFromCollectionButton)) {
            button->SetFlag(kFlagVisible, isCollection);
            button->SetFlag(kFlagEnabled, canRemove);
        }
        if (Window *const button = ChildOf(mCornerWin[layout], kRemoveCustomContentButton)) {
            button->SetFlag(kFlagVisible, canRemove && !isCollection);
            button->SetFlag(kFlagEnabled, canRemove);
        }
        if (Window *const button = ChildOf(mContainerWin[layout], kSortCollectionButton))
            button->SetFlag(kFlagVisible, isCollection);
    }
}

// ---- the selection ---------------------------------------------------------------------------------------------------

cITSProduct *cTSWinProcCatalog::GetSelectedProduct() { return GetProductAt(GetFirstSelectedId()); }

void cTSWinProcCatalog::SelectProduct(cITSProduct *product)
{
    for (uint32_t i = 0; i < mProducts.size(); ++i) {
        if (mProducts[i].Get() != product) continue;
        SetItemSelected(i, true, false, true);
        return;
    }
}

void cTSWinProcCatalog::Select(uint32_t index, bool notify, bool showDescription)
{
    SetItemSelected(index, true, false, true);
    OnSelected(index, notify, showDescription);
}

// The index is signed here: -1, for none, isn't past the end.
void cTSWinProcCatalog::OnSelected(uint32_t index, bool notify, bool showDescription)
{
    if (!mWindow || static_cast<int32_t>(index) >= static_cast<int32_t>(mProducts.size())) return;
    UpdateButtons();
    if (showDescription && !mSelectedIds.empty()) ShowDescription(index);
    if (notify && !mSelectedIds.empty()) TellOwner(kCommandProductSelected);
}

// The manager sends it to the window that the grid's window has as its user data.
void cTSWinProcCatalog::TellOwner(int32_t command)
{
    auto *const manager = As<ifaces::cIGZWinMgr>(mWindow->GetWinMgr());
    cITSProduct *const selected = GetSelectedProduct();
    manager->SendWinMessage(As<cIGZWin>(reinterpret_cast<void *>(mWindow->GetUserData())), WindowMessage::kCommand,
                            command, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(selected)), 0);
}

void cTSWinProcCatalog::ShowDescription(uint32_t index)
{
    if (!mDescription) {
        mDescription = new cTSWinProcProductDescriptionPopup(IsInNeighborhood() ? kNeighborhoodDescriptionScript
                                                                                : kDescriptionScript);
        if (!mDescription->GetPopup()->LoadWindow()) mDescription = nullptr;
    }
    if (!mDescription) return;
    cITSWinProcPopup *const popup = mDescription->GetPopup();
    SetAnchor(*this, popup);
    popup->SetAvoidRect(mWindow->GetScreenAreaPtr());
    mDescription->SetIsForCommunityLot(mIsForCommunityLot);
    const bool usesBusinessPrice = UsesBusinessPrices();
    mDescription->SetUsesBusinessPrice(usesBusinessPrice);
    cITSProduct *const product = mProducts[index].Get();
    mDescription->SetProduct(product, CanAfford(product, usesBusinessPrice));
    popup->SetParentWindow(As<cIGZUnknown>(mWindow.Get()));
    const uint32_t cell = GetFirstSelectedCellIndex();
    if (cell == kNoSelection) popup->Show();
    else popup->RequestShow(mCells[cell].mWindow.Get(), kDescriptionDelay);
}

void cTSWinProcCatalog::HideDescription()
{
    if (mDescription) mDescription->GetPopup()->Hide();
}

// ---- the buttons -----------------------------------------------------------------------------------------------------

bool cTSWinProcCatalog::RemoveFromCollection()
{
    const cRZAutoRefCount<cITSProduct> product(GetSelectedProduct());
    if (!mCollection || !product) return true;
    cITSUICollectionsSupport *const collections = CollectionsSupport();
    if (!collections) return true;
    CollectionItemId item;
    if (!collections->GetItemIdForProduct(As<cIGZUnknown>(product.Get()), &item)) return true;
    cITSMainToolbar *const toolbar = Toolbar();
    if (!toolbar) return true;
    const TableText title(kCollectionTexts, kRemoveFromCollectionTitle, kTextGroup);
    const TableText question(kCollectionTexts, kRemoveFromCollectionText, kTextGroup);
    if (toolbar->ShowDialog(question.AsInterface(), title.AsInterface(), kYesNoDialog, 0, nullptr) == kAnswerYes &&
        collections->RemoveItemFromCollection(mCollection.Get(), &item)) {
        static_cast<cITSWinProcCatalog *>(this)->ShowCollection(mCollection.Get());
        TellOwner(kCommandCollectionChanged);
    }
    return true;
}

bool cTSWinProcCatalog::SortCollection()
{
    const nhood_ui::UIServicesRef services;
    auto *const dialogs =
        services.Get() ? static_cast<cITSUIDialogService *>(services.Get()->GetService2()) : nullptr;
    const cRZAutoRefCount<cITSWinProcProductSortDialog> dialog(dialogs ? dialogs->GetProductSortDialog() : nullptr);
    if (dialog) {
        dialog->SetCollection(mCollection.Get());
        dialog->Run();
    }
    static_cast<cITSWinProcCatalog *>(this)->ShowCollection(mCollection.Get());
    static_cast<cITSWinProcGrid *>(this)->UpdateLayout();
    return true;
}

bool cTSWinProcCatalog::RemoveCustomContent()
{
    const cRZAutoRefCount<cITSProduct> product(GetSelectedProduct());
    if (!product) return true;
    const CustomContentRef customContent;
    uint32_t selected = GetFirstSelectedId();

    // It must not be in use: another roof pattern is selected, or the tool that places the object is let go.
    cRZAutoRefCount<cIRoofPatternProduct> roofPattern;
    if (product->QueryInterface(kRoofPatternProductIid, roofPattern.AsPPVoid())) {
        if (mProducts.size() < 2) return false;
        const uint32_t current = GetFirstSelectedId();
        Select(current == kNoSelection || current == 0 ? 1 : 0, true, false);
    } else if (ObjectProductOf(product.Get())) {
        cITSMainToolbar *const toolbar = Toolbar();
        if (toolbar->PanelMode() == cITSMainToolbar::kBuildMode) toolbar->SelectBuildTool(kPlaceObjectTool, nullptr);
        else if (toolbar->PanelMode() == cITSMainToolbar::kBuyMode) toolbar->SelectBuyTool(kPlaceObjectTool, nullptr);
        ClearSelection();
    }
    if (cITSUserToolUndoManager *const undo = Toolbar()->GetUndoManager()) undo->ClearAll();

    auto *const content = As<cIContentProduct>(product.Get());
    const TableText title(kCustomContentTexts, kRemoveCustomContentTitle, kTextGroup);
    if (customContent->CanRemove(content)) {
        const TableText question(kCustomContentTexts, kRemoveCustomContentText, kTextGroup);
        if (Toolbar()->ShowDialog(question.AsInterface(), title.AsInterface(), kYesNoDialog, 0, nullptr) == kAnswerYes) {
            ContentProductSet removed;
            if (customContent->Remove(content, &removed)) {
                for (const ContentProductRef &gone : removed) {
                    const auto found = std::find_if(mProducts.begin(), mProducts.end(), [&gone](const auto &shown) {
                        return As<cIContentProduct>(shown.Get()) == gone.Get();
                    });
                    if (found != mProducts.end()) mProducts.erase(found);
                }
                selected = kNoSelection;
            }
        }
    } else if (cITSMainToolbar *const toolbar = Toolbar()) {
        const TableText isInUse(kCustomContentTexts, kInUseText, kTextGroup);
        toolbar->ShowDialog(isInUse.AsInterface(), title.AsInterface(), kNoticeDialog, 0, nullptr);
    }
    static_cast<cITSWinProcGrid *>(this)->UpdateLayout();
    Select(selected, true, false);
    return true;
}
