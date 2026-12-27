// cTSWinProcPanelRewards (src/ui/cTSWinProcPanelRewards.h).
#include "ui/cTSWinProcPanelRewards.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZString.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectTable.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ts/cTSWantSimulator.h" // WantGetSecondaryAspiration
#include "ui/ChildWindows.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUCPState.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSWinProcAddToInventoryPanel.h"
#include "ui/cTSWinProcAspirationRewardsCatalog.h"
#include "ui/cTSWinProcCareerRewardsCatalog.h"
#include "ui/cTSWinProcInventoryNew.h"
#include "ui/cTSWinProcShoppingCart.h"

#pragma comment(linker, "/alternatename:_cTSWinProcPanelRewards_Constructor=??0cTSWinProcPanelRewards@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPanelRewards_Destructor=??1cTSWinProcPanelRewards@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelRewards_vftable=??_7cTSWinProcPanelRewards@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelRewards_face_vftable=??_7cTSWinProcPanelRewards@@6BcITSWinProcUCPSubPanel@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelRewards_rewards_vftable=??_7cTSWinProcPanelRewards@@6BcITSWinProcPanelRewards@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPanelRewards_target_vftable=??_7cTSWinProcPanelRewards@@6BcIGZMessageTarget2@@@")

namespace {

using Panel = cTSWinProcPanelRewards;

// The interface's messages.
constexpr uint32_t kMsgRewardPointsChanged = 0x8dac8cfc; // what cTSUIBridge sends for its kRewardPointsChanged
constexpr uint32_t kMsgCareerRewardsChanged = 0xcdb87338;
constexpr uint32_t kMsgLayoutChanged = 0x2f5d1d55; // for the grids

// The game's messages.
constexpr uint32_t kMsgCancelTool = 0xac4dffc4;     // the tool, and a word DoMessage only wants to be 0 (0x6698b4)
constexpr uint32_t kMsgItemPlaced = 0x98;           // or put back; what happened (ItemChange), whether to an item, its object
constexpr uint32_t kMsgObjectPickedUp = 0xac76f61e; // the object, and a text nothing uses
constexpr uint32_t kMsgInventoryChanged = 0xac76f625;
constexpr uint32_t kMsgPutObject = 0xb18c57ae; // the object

constexpr uint32_t kBuyTool = 0x492def1c;
constexpr uint32_t kStringIid = 0x089b7dc8;

enum ItemChange : uint32_t { kItemTaken = 1, kItemReturned = 2, kItemTakenAgain = 3 };

// The commands of the grids and the buttons.
enum Command : uint32_t {
    kCommandButtonToggled = 0x287259f6, // cGZWinBtn's
    kCommandItemsChanged = 0x708d9e24,
    kCommandItemSelected = 0x8dacdcaf, // the object's id; whether it can be used
    kCommandInventoryEmpty = 0xef792723,
};

// The value of the user control panel's state that remembers the mode for the next panel.
constexpr uint32_t kModeState = 0x8db06363;

// The aspirations (person data 0x2e holds one, and with a second the two together) and their buttons in a group.
constexpr uint32_t kAspirationData = 0x2e;
struct AspirationButton {
    uint32_t mButton, mAspiration;
};
constexpr AspirationButton kAspirationButtonOf[] = {
    {5, 1},     // romance
    {1, 2},     // family
    {2, 4},     // fortune
    {3, 0x10},  // popularity
    {4, 0x20},  // knowledge
    {6, 0x40},  // growing up
    {7, 0x80},  // pleasure
    {8, 0x100}, // grilled cheese
};
constexpr uint32_t kAspirationButtonCount = 8; // numbered from 1

// The grid as `Grid`, null when it is none.
template <class Grid> cRZAutoRefCount<Grid> GridAs(const cRZAutoRefCount<cITSWinProcRewardsCatalog> &catalog)
{
    cRZAutoRefCount<Grid> grid;
    if (catalog) catalog->QueryInterface(Grid::kIID, grid.AsPPVoid());
    return grid;
}

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

cITSUserToolUndoManager *UndoManager() { return Toolbar() ? Toolbar()->GetUndoManager() : nullptr; }

cITSUCPState *PanelState() { return Toolbar()->GetControlPanelState(); }

cRZAutoRefCount<cITSPerson> SelectedPerson()
{
    cITSGlobals *const globals = TSGlobals();
    auto *const bridge = globals ? static_cast<cITSUIBridge *>(globals->GetUIBridge()) : nullptr;
    return cRZAutoRefCount<cITSPerson>(bridge ? bridge->GetSelectedPerson() : nullptr);
}

// The person's first aspiration.
uint32_t AspirationOf(cITSPerson *person)
{
    const auto aspirations = static_cast<uint16_t>(person->GetPersonData(kAspirationData, 1));
    const int16_t second = WantGetSecondaryAspiration(As<ifaces::cITSPerson>(person));
    return second > 0 ? aspirations ^ static_cast<uint16_t>(second) : aspirations;
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcPanelRewards::cTSWinProcPanelRewards()
{
    for (uint32_t id : {kMsgRewardPointsChanged, kMsgCareerRewardsChanged, kMsgLayoutChanged}) mNotifications.mIds.insert(id);
    for (uint32_t id : {kMsgCancelTool, kMsgItemPlaced, kMsgObjectPickedUp, kMsgInventoryChanged, kMsgPutObject})
        mMessageIds.insert(id);
}

cTSWinProcPanelRewards::~cTSWinProcPanelRewards() noexcept {}

cITSWinProcPanelRewards *cTSWinProcPanelRewards::Create() { return new cTSWinProcPanelRewards; }

bool cTSWinProcPanelRewards::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPanelRewards::kIID) return cTSWinProcUCPSubPanel::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPanelRewards *>(this);
    AddRef();
    return true;
}

bool cTSWinProcPanelRewards::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcUCPSubPanel::OnGenMessage5(window, message)) return false;
    mNotifications.AddNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.AddNotifications(this, nullptr);
    if (!PanelWindow()) return false;

    mCareerCatalog = new cTSWinProcCareerRewardsCatalog;
    AttachChildWinProc(PanelWindow(), kCareerGrid, mCareerCatalog.Get());

    mAspirationCatalog = new cTSWinProcAspirationRewardsCatalog;
    AttachChildWinProc(PanelWindow(), kAspirationGrid, mAspirationCatalog.Get());

    mInventoryGrid = new cTSWinProcInventoryNew(this);
    AttachChildWinProc(PanelWindow(), kInventoryGrid, mInventoryGrid.Get());

    mCartGrid = new cTSWinProcShoppingCart(this);
    AttachChildWinProc(PanelWindow(), kCartGrid, mCartGrid.Get());

    mAddToInventory = new cTSWinProcAddToInventoryPanel;
    AttachChildWinProc(PanelWindow(), kAddToInventoryPanel, mAddToInventory.Get());

    if (cITSUCPState *const state = PanelState()) state->GetUint32(kModeState, &mMode);
    return true;
}

bool cTSWinProcPanelRewards::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (cITSUCPState *const state = PanelState()) state->SetUint32(kModeState, mMode);
    mNotifications.RemoveNotifications(nullptr, As<cIGZUnknown>(window));
    mMessageIds.RemoveNotifications(this, nullptr);
    mCareerCatalog = nullptr;
    mAspirationCatalog = nullptr;
    mInventoryGrid = nullptr;
    mAddToInventory = nullptr; // but not the cart, which goes with the panel
    return cTSWinProcUCPSubPanel::OnGenMessage6(window, message);
}

// ---- messages and commands -------------------------------------------------------------------------------------------

bool cTSWinProcPanelRewards::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (IsWindowVisibleInHierarchy(As<cIGZWin>(window)) && IsEnabled()) {
        if (message->id == kMsgRewardPointsChanged) {
            if (mAspirationCatalog) ShowRewardButton(mAspirationCatalog.Get(), kAspirationButtons, kAspirationButtonsNoReward);
            SetSelectedObject(0, true);
            return true;
        }
        if (message->id == kMsgCareerRewardsChanged) {
            if (mCareerCatalog) ShowRewardButton(mCareerCatalog.Get(), kCareerButton, kCareerButtonNoReward);
            SetSelectedObject(0, true);
            return true;
        }
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcPanelRewards::DoMessage(void *message)
{
    if (!IsWindowVisibleInHierarchy(PanelWindow()) || !message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    if (!static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid()) || !IsEnabled())
        return false;

    switch (data->GetType()) {
    case kMsgItemPlaced:
        UpdateUndoButtons();
        if (mMode == kInventory && data->GetData2() == 1)
            OnInventoryChanged(data->GetData1(), static_cast<int16_t>(data->GetData3()));
        return true;
    case kMsgCancelTool:
        if (data->GetData1() == kBuyTool && data->GetData2() == 0) SetSelectedObject(0, true);
        return true;
    case kMsgObjectPickedUp:
        if (mMode == kInventory) OfferObject(static_cast<int16_t>(data->GetData1()), data.Get());
        return true;
    case kMsgInventoryChanged:
        if (mMode != kInventory) return true;
        if (const auto inventory = GridAs<cTSWinProcInventoryNew>(mInventoryGrid)) {
            if (inventory->IsEmpty()) ShowAddToInventory(nullptr, nullptr);
            else ShowMode(mMode, false);
        }
        return true;
    case kMsgPutObject:
        if (mMode != kInventory || !IsChildVisible(PanelWindow(), kAddToInventoryPanel)) return true;
        if (const auto inventory = GridAs<cTSWinProcInventoryNew>(mInventoryGrid))
            inventory->PutObject(static_cast<int16_t>(data->GetData1()));
        ShowMode(mMode, false);
        return true;
    default:
        return false;
    }
}

void cTSWinProcPanelRewards::OnInventoryChanged(uint32_t change, int16_t objectId)
{
    const auto inventory = GridAs<cTSWinProcInventoryNew>(mInventoryGrid);
    if (!inventory) return;
    if (change == kItemTaken || change == kItemTakenAgain) inventory->SetItemTaken(objectId, true);
    if (change == kItemReturned) inventory->SetItemTaken(objectId, false);
}

// The player picked up an object of the lot: offers to put it into the inventory, if it can go there.
void cTSWinProcPanelRewards::OfferObject(int16_t objectId, void *message)
{
    const cRZAutoRefCount<cITSPerson> person = SelectedPerson();
    if (!person || !person->CanPutInPersonalInventory(objectId)) {
        ShowMode(mMode, false);
        return;
    }
    cRZAutoRefCount<cIGZString> text;
    static_cast<cIGZMessage2Standard *>(message)->GetString(kStringIid, text.AsPPVoid());
    ShowAddToInventory(static_cast<cITSObject *>(TSGlobals()->GetObjectTable()->FindObject(objectId)), text.Get());
}

bool cTSWinProcPanelRewards::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param1)) {
    case kCommandButtonToggled:
        return OnButton(window, message);
    case cTSWinProcAddToInventoryPanel::kCommandAddObject:
        if (mMode != kInventory || !IsChildVisible(PanelWindow(), kAddToInventoryPanel)) return true;
        if (const auto inventory = GridAs<cTSWinProcInventoryNew>(mInventoryGrid))
            inventory->PutObject(static_cast<int16_t>(message->param2));
        ShowMode(mMode, false);
        return true;
    case kCommandItemsChanged:
        if (mMode == kShoppingCart) UpdateUndoButtons();
        return true;
    case kCommandItemSelected: {
        const bool isUsable = message->param3 != 0;
        SetSelectedObject(isUsable ? message->param2 : 0, isUsable);
        return true;
    }
    case kCommandInventoryEmpty:
        if (mMode == kInventory) ShowAddToInventory(nullptr, nullptr);
        return true;
    default:
        return cRZWinProc4::OnCommand(window, message);
    }
}

bool cTSWinProcPanelRewards::OnButton(ifaces::cIGZWin *, WindowMessage *message)
{
    const auto button = static_cast<uint32_t>(message->param2);
    if (button >= 1 && button <= kAspirationButtonCount) {
        ShowMode(kAspirationRewards, false);
        return true;
    }
    switch (button) {
    case kCareerButton:
    case kCareerButtonNoReward:
        ShowMode(kCareerRewards, false);
        return true;
    case kInventoryButton:
    case kCartButton: {
        const Mode mode = button == kInventoryButton ? kInventory : kShoppingCart;
        if (mMode != mode) {
            ShowMode(mode, false);
            if (cITSUserToolUndoManager *const undo = UndoManager()) {
                undo->ClearAll();
                UpdateUndoButtons();
            }
        } else if (PanelWindow()) {
            FindChildAndSetEnabled(PanelWindow(), button, true); // the button of the mode stays down
        }
        return true;
    }
    case kSelectNothingButton:
        SetSelectedObject(0, true);
        return true;
    case kUndoButton:
        if (mMode == kShoppingCart) {
            if (const auto cart = GridAs<cTSWinProcShoppingCart>(mCartGrid)) cart->Undo();
        } else if (cITSUserToolUndoManager *const undo = UndoManager()) {
            if (undo->CanUndo()) undo->Undo();
        }
        return true;
    case kRedoButton:
        if (mMode == kShoppingCart) {
            if (const auto cart = GridAs<cTSWinProcShoppingCart>(mCartGrid)) cart->Redo();
        } else if (cITSUserToolUndoManager *const undo = UndoManager()) {
            if (undo->CanRedo()) undo->Redo();
        }
        return true;
    default:
        return false;
    }
}

// ---- the controls ----------------------------------------------------------------------------------------------------

void cTSWinProcPanelRewards::ShowChild(uint32_t child, bool shown)
{
    SetChildFlagNotify(As<ifaces::cIGZWin>(PanelWindow()), child, shown, 0);
}

void cTSWinProcPanelRewards::ShowRewardButton(cITSWinProcRewardsCatalog *catalog, uint32_t button, uint32_t noRewardButton)
{
    const bool hasReward = catalog->HasAvailableItem();
    ShowChild(button, hasReward);
    ShowChild(noRewardButton, !hasReward);
}

// Of the buttons for the aspiration rewards, the one with the person's aspiration.
void cTSWinProcPanelRewards::ShowAspiration(uint32_t aspiration)
{
    for (uint32_t group : {kAspirationButtons, kAspirationButtonsNoReward})
        for (const AspirationButton &button : kAspirationButtonOf)
            SetChildFlagNotify(PanelWindow()->GetChildWindowFromID(group), button.mButton, button.mAspiration == aspiration, 0);
}

void cTSWinProcPanelRewards::EnableAspirationButtons(bool enabled)
{
    if (!PanelWindow()) return;
    ifaces::cIGZWin *const window = As<ifaces::cIGZWin>(PanelWindow());
    SetWindowEnabled(window, kAspirationButtons, enabled);
    SetWindowEnabled(window, kAspirationButtonsNoReward, enabled);
    for (uint32_t group : {kAspirationButtons, kAspirationButtonsNoReward})
        for (const AspirationButton &button : kAspirationButtonOf)
            SetWindowEnabled(PanelWindow()->GetChildWindowFromID(group), button.mButton, enabled);
}

// Presses the button of the mode and lets the others up.
void cTSWinProcPanelRewards::SelectModeButton()
{
    FindChildAndSetEnabled(PanelWindow(), kCareerButton, mMode == kCareerRewards);
    FindChildAndSetEnabled(PanelWindow(), kCareerButtonNoReward, mMode == kCareerRewards);
    for (uint32_t group : {kAspirationButtons, kAspirationButtonsNoReward})
        for (uint32_t button = 1; button <= kAspirationButtonCount; ++button)
            FindChildAndSetEnabled(PanelWindow()->GetChildWindowFromID(group), button, mMode == kAspirationRewards);
    FindChildAndSetEnabled(PanelWindow(), kInventoryButton, mMode == kInventory);
    FindChildAndSetEnabled(PanelWindow(), kCartButton, mMode == kShoppingCart);
}

void cTSWinProcPanelRewards::ShowModeControls(bool first, bool askGrids)
{
    if (!PanelWindow()) return;
    ShowChild(kCareerControlsA, first && mMode == kCareerRewards);
    ShowChild(kCareerControlsB, !first && mMode == kCareerRewards);
    ShowChild(kAspirationControlsA, first && mMode == kAspirationRewards);
    ShowChild(kAspirationControlsB, !first && mMode == kAspirationRewards);

    bool isExpanded = mInventoryGrid && askGrids && mInventoryGrid->IsExpanded();
    ShowChild(kInventoryControlsA, first && mMode == kInventory && !isExpanded);
    ShowChild(kInventoryControlsB, !first && mMode == kInventory && !isExpanded);
    ShowChild(kInventoryExpandedA, first && mMode == kInventory && isExpanded);
    ShowChild(kInventoryExpandedB, !first && mMode == kInventory && isExpanded);

    isExpanded = mCartGrid && askGrids && mCartGrid->IsExpanded();
    ShowChild(kCartControlsA, first && mMode == kShoppingCart && !isExpanded);
    ShowChild(kCartControlsB, !first && mMode == kShoppingCart && !isExpanded);
    ShowChild(kCartExpandedA, first && mMode == kShoppingCart && isExpanded);
    ShowChild(kCartExpandedB, !first && mMode == kShoppingCart && isExpanded);
}

void cTSWinProcPanelRewards::RefreshModeControls()
{
    if (PanelWindow()) ShowModeControls(mWantsShown, true);
}

void cTSWinProcPanelRewards::UpdateUndoButtons()
{
    bool canUndo = false;
    bool canRedo = false;
    if (mMode == kShoppingCart) {
        if (const auto cart = GridAs<cTSWinProcShoppingCart>(mCartGrid)) {
            canUndo = cart->CanUndo();
            canRedo = cart->CanRedo();
        }
    } else if (cITSUserToolUndoManager *const undo = UndoManager()) {
        canUndo = undo->CanUndo();
        canRedo = undo->CanRedo();
    }
    SetWindowEnabled(As<ifaces::cIGZWin>(PanelWindow()), kUndoButton, mEnabled && canUndo);
    SetWindowEnabled(As<ifaces::cIGZWin>(PanelWindow()), kRedoButton, mEnabled && canRedo);
}

void cTSWinProcPanelRewards::SetSelectedObject(uint32_t object, bool clearGrids)
{
    if (IsEnabled()) {
        FindChildAndSetEnabled(PanelWindow(), kSelectNothingButton, object == 0);
        if (Toolbar()) Toolbar()->PlaceReward(object, mMode == kInventory);
        if (object != 0 || !clearGrids) return;
    }
    if (mCareerCatalog) mCareerCatalog->SelectItem(-1);
    if (mAspirationCatalog) mAspirationCatalog->SelectItem(-1);
    if (mInventoryGrid) mInventoryGrid->SelectItem(-1);
}

// ---- the modes -------------------------------------------------------------------------------------------------------

bool cTSWinProcPanelRewards::IsModeAvailable(uint32_t mode)
{
    switch (mode) {
    case kCareerRewards: {
        const cRZAutoRefCount<cITSPerson> person = SelectedPerson();
        if (person && !person->IsAdult() && !person->IsTeen() && !person->IsElder()) return false;
        return IsEnabled();
    }
    case kAspirationRewards: {
        const cRZAutoRefCount<cITSPerson> person = SelectedPerson();
        return !(person && person->IsBaby()) && IsEnabled();
    }
    case kShoppingCart: {
        const auto cart = GridAs<cTSWinProcShoppingCart>(mCartGrid);
        return !cart || !cart->IsCartEmpty(mPersonId);
    }
    default:
        return true;
    }
}

// Opens or closes the grid of the mode, if it is one that has to be. An open one has the person's items loaded.
void cTSWinProcPanelRewards::OpenGrid(uint32_t mode, bool open)
{
    if (mode == kInventory) {
        if (const auto inventory = GridAs<cTSWinProcInventoryNew>(mInventoryGrid)) {
            inventory->SetItemsEnabled(IsEnabled());
            inventory->SetOpen(open, mPersonId);
        }
    } else if (mode == kShoppingCart) {
        if (const auto cart = GridAs<cTSWinProcInventory>(mCartGrid)) {
            cart->SetItemsEnabled(IsEnabled());
            cart->SetOpen(open, mPersonId);
        }
    }
}

void cTSWinProcPanelRewards::ShowMode(uint32_t mode, bool refresh)
{
    if (!IsEnabled() && mode != kShoppingCart) mode = kInventory;
    const uint32_t previous = mMode;
    const bool isChanged = mode != previous;
    if (isChanged) {
        mMode = mode;
        if (cITSUserToolUndoManager *const undo = UndoManager()) {
            undo->ClearAll();
            UpdateUndoButtons();
        }
    }
    const bool opens = isChanged || refresh;
    if (opens && (mMode == kInventory || mMode == kShoppingCart) && Toolbar())
        Toolbar()->SetRewardToolActive(mMode == kInventory && mEnabled);
    if (!PanelWindow()) return;

    if (mCareerCatalog) mCareerCatalog->SetVisible(mMode == kCareerRewards);
    if (mAspirationCatalog) mAspirationCatalog->SetVisible(mMode == kAspirationRewards);
    if (mInventoryGrid) mInventoryGrid->SetVisible(mMode == kInventory);
    ShowChild(kAddToInventoryPanel, false);
    if (mCartGrid) mCartGrid->SetVisible(mMode == kShoppingCart);
    ShowModeControls(mWantsShown, true);
    SelectModeButton();

    for (uint32_t grid : {kInventory, kShoppingCart}) {
        if (opens && mMode == grid) OpenGrid(grid, true);
        else if (isChanged && previous == grid) OpenGrid(grid, false);
    }
    if (refresh) SetSelectedObject(0, true);
}

void cTSWinProcPanelRewards::ShowAddToInventory(cITSObject *object, const cIGZString *unused)
{
    if (mMode != kInventory || !IsEnabled()) return;
    if (mCareerCatalog) mCareerCatalog->SetVisible(false);
    if (mAspirationCatalog) mAspirationCatalog->SetVisible(false);
    if (mInventoryGrid) mInventoryGrid->SetVisible(false);
    if (!mAddToInventory) return;
    mAddToInventory->ShowObject(object, unused);
    ShowModeControls(mWantsShown, false);
    ShowChild(kAddToInventoryPanel, true);
}

// ---- showing and hiding ----------------------------------------------------------------------------------------------

void cTSWinProcPanelRewards::UnidentifiedPanel4()
{
    if (!PanelWindow()) return;
    if (cITSUserToolUndoManager *const undo = UndoManager()) undo->ClearAll();
    ifaces::cIGZWin *const window = As<ifaces::cIGZWin>(PanelWindow());
    SetWindowEnabled(window, kSelectNothingButton, mEnabled);
    UpdateUndoButtons();

    int16_t personId = 0;
    if (const cRZAutoRefCount<cITSPerson> person = SelectedPerson()) {
        if (!IsModeAvailable(mMode)) mMode = kInventory;
        personId = static_cast<int16_t>(As<cITSObject>(person->GetSimObject())->GetObjectId());
        ShowAspiration(AspirationOf(person.Get()));
    }
    if (mCareerCatalog) {
        const bool isAvailable = IsModeAvailable(kCareerRewards);
        ShowRewardButton(mCareerCatalog.Get(), kCareerButton, kCareerButtonNoReward);
        SetWindowEnabled(window, kCareerButton, isAvailable);
        SetWindowEnabled(window, kCareerButtonNoReward, isAvailable);
    }
    if (mAspirationCatalog) {
        const bool isAvailable = IsModeAvailable(kAspirationRewards);
        ShowRewardButton(mAspirationCatalog.Get(), kAspirationButtons, kAspirationButtonsNoReward);
        EnableAspirationButtons(isAvailable);
    }
    const bool hasCart = IsModeAvailable(kShoppingCart);
    SetWindowEnabled(window, kCartButton, hasCart);
    if (!hasCart && mMode == kShoppingCart) mMode = kInventory;
    SetPersonId(personId);
    ShowMode(mMode, true);
}

void cTSWinProcPanelRewards::SetPersonId(int16_t personId)
{
    if (personId == mPersonId) return;
    OpenGrid(mMode, false);
    mPersonId = personId;
}

void cTSWinProcPanelRewards::SetShown(bool shown)
{
    const bool wasShown = IsShown();
    cTSWinProcUCPSubPanel::SetShown(shown);
    if (wasShown && !shown) OpenGrid(mMode, false);
}

void cTSWinProcPanelRewards::UnidentifiedPanel9(uint32_t shown)
{
    if (static_cast<uint8_t>(shown) == 0) OpenGrid(mMode, false);
}

void cTSWinProcPanelRewards::SetWantsShown(uint32_t first)
{
    mWantsShown = static_cast<uint8_t>(first) != 0;
    if (!PanelWindow()) return;
    ShowModeControls(mWantsShown, true);
    if (mCareerCatalog) mCareerCatalog->SetWantsShown(first);
    if (mAspirationCatalog) mAspirationCatalog->SetWantsShown(first);
    if (mInventoryGrid) {
        mInventoryGrid->SetWantsShown(first);
        if (mMode == kInventory) OpenGrid(kInventory, PanelWindow()->IsVisible());
    }
    if (mCartGrid) {
        mCartGrid->SetWantsShown(first);
        if (mMode == kShoppingCart) OpenGrid(kShoppingCart, PanelWindow()->IsVisible());
    }
}

void cTSWinProcPanelRewards::SetEnabled(bool enabled)
{
    if (enabled == mEnabled) return;
    mEnabled = enabled;
    if (Toolbar()) Toolbar()->SetRewardToolActive(mEnabled && mMode != kShoppingCart);
    if (PanelWindow() && PanelWindow()->IsVisible()) UnidentifiedPanel4();
}

// ---- the game's slot RVAs --------------------------------------------------------------------------------------------

using Adapters = cTSWinProcPanelRewardsAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcPanelRewards *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcPanelRewards::~cTSWinProcPanelRewards();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButton(window, message);
}
void __fastcall Adapters::UnidentifiedPanel4(cITSWinProcUCPSubPanel *face)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel4();
}
void __fastcall Adapters::SetShown(cITSWinProcUCPSubPanel *face, void *, bool shown)
{
    static_cast<Self *>(face)->Self::SetShown(shown);
}
void __fastcall Adapters::UnidentifiedPanel9(cITSWinProcUCPSubPanel *face, void *, uint32_t shown)
{
    static_cast<Self *>(face)->Self::UnidentifiedPanel9(shown);
}
void __fastcall Adapters::SetWantsShown(cITSWinProcUCPSubPanel *face, void *, uint32_t first)
{
    static_cast<Self *>(face)->Self::SetWantsShown(first);
}
void __fastcall Adapters::SetEnabled(cITSWinProcPanelRewards *face, void *, bool enabled)
{
    static_cast<Self *>(face)->Self::SetEnabled(enabled);
}
void __fastcall Adapters::ShowModeControls(cITSWinProcPanelRewards *face, void *, bool first, bool askGrids)
{
    static_cast<Self *>(face)->Self::ShowModeControls(first, askGrids);
}
void __fastcall Adapters::RefreshModeControls(cITSWinProcPanelRewards *face)
{
    static_cast<Self *>(face)->Self::RefreshModeControls();
}
bool __fastcall Adapters::DoMessage(cIGZMessageTarget2 *face, void *, void *message)
{
    return static_cast<Self *>(face)->Self::DoMessage(message);
}
