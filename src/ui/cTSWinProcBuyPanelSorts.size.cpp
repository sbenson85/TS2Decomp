// The tabs of the buy mode's panel (src/ui/cTSWinProcBuyPanel.h), the pages to pick a sort from, and the catalogue beside
// them.
#include "ui/cTSWinProcBuyPanel.h"

#include "app/AppInit.h"
#include "cas/cTSBinInfo.h"
#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCustomContentSupportProducts.h" // cIObjectProduct
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/BoolSettings.h"
#include "ui/CatalogProducts.h"
#include "ui/RewardProducts.h"
#include "ui/UIQueries.h"
#include "ui/cTSMainToolbar.h"

namespace {

using Panel = cTSWinProcBuyPanel;

// The frame of each tab holds its pages: the top one, where a sort is picked, and those that narrow it down.
constexpr uint32_t kFunctionFrame = 0xa00;
constexpr uint32_t kFunctionTopPage = 0xa000;
constexpr uint32_t kRoomFrame = 0xc00;
constexpr uint32_t kRoomTopPage = 0xc000;
constexpr uint32_t kRoomPage = 0xd000;
constexpr uint32_t kRoomBackButton = 0xda00;
constexpr uint32_t kCollectionFrame = 0xe00;
constexpr uint32_t kCommunityFrame = 0xf00;
constexpr uint32_t kCommunityTopPage = 0xf000;
constexpr uint32_t kCommunityPage = 0xa0000;

struct TabControls {
    uint32_t mTab;
    uint32_t mButton;
    uint32_t mFrame;
    uint32_t mHomeStart, mBusinessStart; // the start of the panel's background
};
constexpr TabControls kTabs[] = {
    {Panel::kFunctionTab, Panel::kFunctionTabButton, kFunctionFrame, 0x4cc48aa1, 0x5cc48aa1},
    {Panel::kRoomTab, Panel::kRoomTabButton, kRoomFrame, 0x4cc48aa2, 0x5cc48aa2},
    {Panel::kCollectionTab, Panel::kCollectionTabButton, kCollectionFrame, 0x4cc48aa3, 0x5cc48aa3},
    {Panel::kCommunityTab, Panel::kCommunityTabButton, kCommunityFrame, 0x4cc48aa5, 0x5cc48aa5},
};
constexpr uint32_t kHomeStrip = 0x4cc48aa6, kHomeCap = 0x4cc48aa4;
constexpr uint32_t kBusinessStrip = 0x5cc48aa6, kBusinessCap = 0x5cc48aa4;

struct SubsortButton {
    uint32_t mButton; // 0 for none
    int32_t mSubsort;
};

// A function sort: its buttons on the top page, on the page of a room and on that of a community sort, and its own page with
// the subsorts. The last button of a page is for all of them.
struct FunctionPage {
    int32_t mSort;
    uint32_t mButton, mRoomButton, mCommunityButton;
    uint32_t mPage, mBackButton;
    SubsortButton mSubsorts[8];
};
constexpr FunctionPage kFunctionPages[Panel::kFunctionSortCount] = {
    {Panel::kSeating, 0xa100, 0xd100, 0xa1000, 0xb100, 0xb110,
     {{0xb120, 1}, {0xb130, 2}, {0xb140, 4}, {0xb150, 8}, {0xb180, 0x10}, {0xb160, 0x80}, {0xb170, Panel::kAllSubsorts}}},
    {Panel::kSurfaces, 0xa200, 0xd200, 0xa2000, 0xb200, 0xb210,
     {{0xb220, 1}, {0xb230, 2}, {0xb240, 4}, {0xb250, 8}, {0xb280, 0x10}, {0xb290, 0x20}, {0xb260, 0x80},
      {0xb270, Panel::kAllSubsorts}}},
    {Panel::kAppliances, 0xa300, 0xd300, 0xa5000, 0xb300, 0xb310,
     {{0xb320, 1}, {0xb330, 2}, {0xb340, 4}, {0xb350, 8}, {0xb360, 0x80}, {0xb370, Panel::kAllSubsorts}}},
    {Panel::kElectronics, 0xa400, 0xd400, 0xa4000, 0xb400, 0xb410,
     {{0xb420, 1}, {0xb430, 2}, {0xb440, 4}, {0xb450, 8}, {0xb460, 0x80}, {0xb470, Panel::kAllSubsorts}}},
    {Panel::kPlumbing, 0xa500, 0xd500, 0xa6000, 0xb500, 0xb510,
     {{0xb520, 1}, {0xb530, 2}, {0xb540, 4}, {0xb550, 8}, {0xb560, 0x80}, {0xb570, Panel::kAllSubsorts}}},
    {Panel::kDecorative, 0xa600, 0xd600, 0xa3000, 0xb600, 0xb610,
     {{0xb650, 8}, {0xb630, 2}, {0xb620, 1}, {0xb690, 4}, {0xb680, 0x10}, {0xb640, 0x20}, {0xb660, 0x80},
      {0xb670, Panel::kAllSubsorts}}},
    {Panel::kGeneral, 0xa700, 0xd700, 0xa8000, 0xb700, 0xb710,
     {{0xb750, 2}, {0xb760, 0x10}, {0xb790, 0x20}, {0xb7a0, 0x40}, {0xb740, 8}, {0xb770, 0x80}, {0xb780, Panel::kAllSubsorts}}},
    {Panel::kLighting, 0xa800, 0xd800, 0xa7000, 0xb800, 0xb810,
     {{0xb820, 1}, {0xb830, 2}, {0xb850, 4}, {0xb840, 8}, {0xb880, 0x10}, {0xb860, 0x80}, {0xb870, Panel::kAllSubsorts}}},
    {Panel::kHobbies, 0xa900, 0xd900, 0xa9000, 0xb900, 0xb910,
     {{0xb920, 1}, {0xb940, 2}, {0xb950, 4}, {0xb980, 8}, {0xb960, 0x80}, {0xb970, Panel::kAllSubsorts}}},
};

// The rooms' buttons on the top page, and the title each has on the page they share.
struct RoomButton {
    int32_t mRoom;
    uint32_t mButton, mTitle;
};
constexpr RoomButton kRoomButtons[] = {
    {Panel::kLivingRoom, 0xc100, 0xe100}, {Panel::kDiningRoom, 0xc200, 0xe200}, {Panel::kOutside, 0xc300, 0xe300},
    {Panel::kMiscRoom, 0xc400, 0xe400},   {Panel::kStudy, 0xc500, 0xe500},      {Panel::kBedroom, 0xc600, 0xe600},
    {Panel::kKitchen, 0xc700, 0xe700},    {Panel::kKidsRoom, 0xc800, 0xe800},   {Panel::kBathroom, 0xc900, 0xe900},
};

// The same of the community sorts, each with a button to go back.
struct CommunityButton {
    int32_t mSort;
    uint32_t mButton, mBackButton, mTitle;
};
constexpr CommunityButton kCommunityButtons[] = {
    {Panel::kDining, 0xf100, 0xb1000, 0xb1001},  {Panel::kShopping, 0xf200, 0xb2000, 0xb2001},
    {Panel::kOutdoor, 0xf300, 0xb3000, 0xb3001}, {Panel::kStreet, 0xf400, 0xb4000, 0xb4001},
    {Panel::kMiscCommunity, 0xf500, 0xb5000, 0xb5001},
};

// Null for kNoSort.
const FunctionPage *FunctionPageOf(int32_t sort)
{
    for (const FunctionPage &page : kFunctionPages)
        if (page.mSort == sort) return &page;
    return nullptr;
}

// The lot is seen as the business of its owner.
bool IsBusinessView() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB())->SeasonView() == 2; }

ifaces::cIGZWin *FindChild(ifaces::cIGZWin *window, uint32_t id)
{
    return static_cast<ifaces::cIGZWin *>(window->GetChildWindowFromIDRecursive(id));
}

void MoveToX(ifaces::cIGZWin *window, int32_t x) { window->MoveTo(x, window->GetTop()); }

// Puts the strip of a background between its start and `right`; hides it when there is no room.
void StretchStrip(ifaces::cIGZWin *strip, ifaces::cIGZWin *start, int32_t right, bool isInUse)
{
    if (!strip) return;
    if (start) MoveToX(strip, start->GetRight());
    if (right > strip->GetLeft()) {
        if (isInUse) strip->SetVisible(1);
        strip->SetWidth(right - strip->GetLeft());
    } else {
        strip->Hide();
    }
}

int32_t EndOf(ifaces::cIGZWin *strip) { return strip->IsVisible() ? strip->GetRight() : strip->GetLeft(); }

// The definition of the object `guid`; null when there is none.
ifaces::cITSObjectDefinition *FindDefinition(uint32_t guid)
{
    if (guid == 0 || !TSGlobals()) return nullptr;
    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    auto *const record = definitions ? static_cast<cITSObjectSelector *>(definitions->FindRecord(guid)) : nullptr;
    return record ? record->GetDefinition() : nullptr;
}

// The tip about painting pictures, a tree of the object that has the tips.
void StartPaintingsTip()
{
    constexpr uint32_t kTipsObject = 0xd4b48aa2;
    auto *const tips = static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(kTipsObject));
    cITSObject *const controller = tips ? FindGlobalSimulationObject() : nullptr;
    // DEVIATION(ub-fix): 0x63b215 runs the tree on the controller object without checking that there is one.
    if (!controller) return;
    uint16_t args[8] = {};
    controller->RunTreeByName(As<ifaces::TreeOwner>(tips->GetBehavior()), 0, "CT - EP8 - Gametips - Paintings", args, 0, 0, 0);
}

} // namespace

// ---- the tabs --------------------------------------------------------------------------------------------------------

void cTSWinProcBuyPanel::SelectTab(uint32_t tab, bool resetTool, bool showTop)
{
    // The game reads "aptSubLotSpecificToolsDisabled" and "aptBaseLotSpecificToolsDisabled" too, and makes nothing of them.
    bool isDormitory = false;
    ReadBoolSetting("dormSpecificToolsDisabled", &isDormitory);
    EnableChild(kEyedropperButton, !isDormitory);
    EnableChild(kSledgehammerButton, !isDormitory);

    const bool isBusiness = IsBusinessView();
    mTab = isBusiness && tab == kCollectionTab ? kFunctionTab : tab;

    ShowChild(kFunctionTabButton, true);
    ShowChild(kCommunityTabButton, mIsCommunityLot);
    ShowChild(kRoomTabButton, !mIsCommunityLot);
    ShowChild(kCollectionTabButton, true);
    EnableChild(kCollectionTabButton, !isDormitory && !isBusiness);
    for (const TabControls &controls : kTabs) {
        const bool isSelected = controls.mTab == mTab;
        SelectButton(controls.mButton, isSelected);
        ShowChild(controls.mHomeStart, isSelected && !isBusiness);
        ShowChild(controls.mBusinessStart, isSelected && isBusiness);
        ShowChild(controls.mFrame, isSelected);
    }
    ShowChild(kHomeStrip, !isBusiness);
    ShowChild(kHomeCap, !isBusiness);
    ShowChild(kBusinessStrip, isBusiness);
    ShowChild(kBusinessCap, isBusiness);

    switch (mTab) {
    case kFunctionTab: ShowFunctionSort(showTop ? kNoSort : mFunctionSort, kNoSort, 0); break;
    case kRoomTab: ShowRoomSort(showTop ? kNoSort : mRoomSort); break;
    case kCollectionTab: ShowCollections(); break;
    case kCommunityTab: ShowCommunitySort(showTop ? kNoSort : mCommunitySort, kNoSort, 0); break;
    default: break;
    }
    if (!mIsToolIdle && resetTool) SelectTool(kPlaceTool, 0, nullptr);
}

// The buttons of the pages. False for any other.
bool cTSWinProcBuyPanel::ShowPageOfButton(uint32_t button)
{
    for (const FunctionPage &page : kFunctionPages) {
        if (button == page.mButton) {
            ShowFunctionSort(page.mSort, kNoSort, 0);
            return true;
        }
        if (button == page.mRoomButton) {
            ShowRoomFunction(page.mSort);
            return true;
        }
        if (button == page.mCommunityButton) {
            ShowCommunityFunction(page.mSort, 0);
            return true;
        }
        if (button == page.mBackButton) {
            SelectTab(mTab, true, true);
            return true;
        }
        for (const SubsortButton &subsort : page.mSubsorts) {
            if (subsort.mButton == 0 || button != subsort.mButton) continue;
            ShowFunctionSubsort(subsort.mSubsort, 0);
            return true;
        }
    }
    for (const RoomButton &room : kRoomButtons) {
        if (button != room.mButton) continue;
        ShowRoomSort(room.mRoom);
        return true;
    }
    for (const CommunityButton &community : kCommunityButtons) {
        if (button == community.mButton) {
            ShowCommunitySort(community.mSort, kNoSort, 0);
            return true;
        }
        if (button == community.mBackButton) {
            SelectTab(mTab, true, true);
            return true;
        }
    }
    if (button != kRoomBackButton) return false;
    SelectTab(mTab, true, true);
    return true;
}

// ---- the layout ------------------------------------------------------------------------------------------------------

// Makes the frame as wide as the page it shows, and the background as wide as the frame. The catalogue comes after it.
void cTSWinProcBuyPanel::ShowPageBeside(ifaces::cIGZWin *frame, ifaces::cIGZWin *page, ifaces::cIGZWin *homeStart,
                                        ifaces::cIGZWin *businessStart)
{
    frame->SetWidth(page->GetRight());
    const bool isBusiness = IsBusinessView();
    if (homeStart) StretchStrip(mHome.mStrip.Get(), homeStart, frame->GetRight(), !isBusiness);
    if (businessStart) StretchStrip(mBusiness.mStrip.Get(), businessStart, frame->GetRight(), isBusiness);
    MoveCatalog(frame->GetRight());
}

void cTSWinProcBuyPanel::MoveCatalog(int32_t left)
{
    if (mCatalog && mCatalog->GetWindow()) MoveToX(mCatalog->GetWindow(), left);
}

void cTSWinProcBuyPanel::Layout()
{
    if (!PanelWindow() || !mCatalog) return;
    const bool isBusiness = IsBusinessView();
    if (mHome.mCap && mHome.mStrip) MoveToX(mHome.mCap.Get(), EndOf(mHome.mStrip.Get()));
    // ORIGINAL-BUG: 0x639b6a puts the cap of the business's background at the top of its strip, not at its own.
    if (mBusiness.mCap && mBusiness.mStrip) mBusiness.mCap->MoveTo(EndOf(mBusiness.mStrip.Get()), mBusiness.mStrip->GetTop());

    ifaces::cIGZWin *const cap = isBusiness ? mBusiness.mCap.Get() : mHome.mCap.Get();
    const bool hasCatalog = mCatalog->IsVisible();
    if (ifaces::cIGZWin *const last = hasCatalog ? mCatalog->GetWindow() : cap) PanelWindow()->SetWidth(last->GetRight());
    if (cap) cap->SetFlag(cGZWin::kFlagVisible, !hasCatalog);
}

// ---- the pages -------------------------------------------------------------------------------------------------------

void cTSWinProcBuyPanel::ShowFunctionSort(int32_t sort, int32_t subsort, uint32_t guid)
{
    mFunctionSort = sort;
    ShowChild(kFunctionTopPage, sort == kNoSort);
    ShowChild(kFunctionTabButton, sort == kNoSort);
    if (mCatalog) mCatalog->Hide();
    for (const FunctionPage &page : kFunctionPages) ShowChild(page.mPage, page.mSort == sort);

    const FunctionPage *const sortPage = FunctionPageOf(sort);
    if (ifaces::cIGZWin *const frame = FindChild(PanelWindow(), kFunctionFrame)) {
        ifaces::cIGZWin *const page = sortPage ? FindChild(frame, sortPage->mPage) : FindChild(PanelWindow(), kFunctionTopPage);
        if (page) ShowPageBeside(frame, page, mHome.mFunctionStart.Get(), mBusiness.mFunctionStart.Get());
        else MoveCatalog(frame->GetRight());
    }

    if (subsort == kNoSort) {
        if (sortPage) ShowFunctionSubsort(mFunctionSubsorts[sortPage - kFunctionPages], 0);
        UpdateSubsortButtons(mFunctionSort);
    } else {
        ShowFunctionSubsort(subsort, guid);
        // ORIGINAL-BUG: 0x63b1fd hands over the subsort for the sort, so the buttons of some other page are updated.
        UpdateSubsortButtons(subsort);
    }
    Layout();
}

void cTSWinProcBuyPanel::ShowFunctionSubsort(int32_t subsort, uint32_t guid)
{
    bool isObjectSelected = false;
    if (mFunctionSort != kNoSort) {
        if (mCatalog && subsort != kNoSort && subsort != kAllSubsorts && !mCatalog->HasFunctionSort(mFunctionSort, subsort))
            subsort = kNoSort;
        if (const FunctionPage *const page = FunctionPageOf(mFunctionSort)) {
            mFunctionSubsorts[page - kFunctionPages] = subsort;
            for (const SubsortButton &button : page->mSubsorts)
                if (button.mButton != 0) SelectButton(button.mButton, button.mSubsort == subsort);
        }
        if (mCatalog && subsort == kNoSort) {
            mCatalog->Hide();
        } else if (mCatalog) {
            mCatalog->Show();
            mCatalog->ShowFunctionSort(mFunctionSort, subsort);
            isObjectSelected = guid != 0 && SelectObject(guid);
        }
        // Paintings are the first subsort of the decorations, but the game doesn't ask for the sort.
        constexpr uint32_t kApartmentLife = 0x10000;
        if ((appinit::HasOptionBits(kApartmentLife) & 0xff) != 0 && subsort == 1) StartPaintingsTip();
    }
    FinishPage(isObjectSelected);
}

void cTSWinProcBuyPanel::ShowRoomSort(int32_t room)
{
    mRoomSort = room;
    const bool isTop = room == kNoSort;
    ShowChild(kRoomTopPage, isTop);
    ShowChild(kRoomTabButton, isTop);
    ShowChild(kRoomPage, !isTop);
    if (mCatalog) mCatalog->Hide();
    if (!isTop) UpdateRoomButtons(room);

    ifaces::cIGZWin *const frame = FindChild(PanelWindow(), kRoomFrame);
    ifaces::cIGZWin *const page = frame ? FindChild(frame, isTop ? kRoomTopPage : kRoomPage) : nullptr;
    // ORIGINAL-BUG: 0x63bbc6 puts the strip of the business's background after the start of the usual one.
    if (page) ShowPageBeside(frame, page, mHome.mRoomStart.Get(), mBusiness.mRoomStart ? mHome.mRoomStart.Get() : nullptr);
    ShowRoomFunction(mRoomFunction);
}

void cTSWinProcBuyPanel::ShowRoomFunction(int32_t function)
{
    if (mRoomSort != kNoSort) {
        for (const RoomButton &room : kRoomButtons) ShowChild(room.mTitle, room.mRoom == mRoomSort);
        if (mCatalog && function != kNoSort && function != kAllSubsorts && !mCatalog->HasRoomSort(mRoomSort, function))
            function = kNoSort;
        mRoomFunction = function;
        for (const FunctionPage &page : kFunctionPages) SelectButton(page.mRoomButton, page.mSort == function);
        if (mCatalog && function == kNoSort) {
            mCatalog->Hide();
        } else if (mCatalog) {
            mCatalog->Show();
            mCatalog->ShowRoomSort(mRoomSort, function);
        }
    }
    FinishPage(false);
}

void cTSWinProcBuyPanel::ShowCommunitySort(int32_t sort, int32_t function, uint32_t guid)
{
    mCommunitySort = sort;
    const bool isTop = sort == kNoSort;
    ShowChild(kCommunityTopPage, isTop);
    ShowChild(kCommunityPage, !isTop);
    ShowChild(kCommunityTabButton, isTop);
    if (mCatalog) mCatalog->Hide();
    if (!isTop) UpdateCommunityButtons(sort);

    ifaces::cIGZWin *const frame = FindChild(PanelWindow(), kCommunityFrame);
    ifaces::cIGZWin *const page = frame ? FindChild(frame, isTop ? kCommunityTopPage : kCommunityPage) : nullptr;
    // ORIGINAL-BUG: 0x63a7de takes the starts of the rooms' tab; nothing uses the community tab's own.
    if (page) ShowPageBeside(frame, page, mHome.mRoomStart.Get(), mBusiness.mRoomStart.Get());
    ShowCommunityFunction(function == kNoSort ? mCommunityFunction : function, guid);
}

void cTSWinProcBuyPanel::ShowCommunityFunction(int32_t function, uint32_t guid)
{
    bool isObjectSelected = false;
    if (mCommunitySort != kNoSort) {
        for (const CommunityButton &community : kCommunityButtons) {
            ShowChild(community.mTitle, community.mSort == mCommunitySort);
            ShowChild(community.mBackButton, community.mSort == mCommunitySort);
        }
        if (mCatalog && function != kNoSort && !mCatalog->HasCommunitySort(mCommunitySort, function)) function = kNoSort;
        mCommunityFunction = function;
        for (const FunctionPage &page : kFunctionPages) SelectButton(page.mCommunityButton, page.mSort == function);
        if (mCatalog && function == kNoSort) {
            mCatalog->Hide();
        } else if (mCatalog) {
            mCatalog->Show();
            mCatalog->ShowCommunitySort(mCommunitySort, function);
            isObjectSelected = guid != 0 && SelectObject(guid);
        }
    }
    FinishPage(isObjectSelected);
}

void cTSWinProcBuyPanel::ShowCollections()
{
    if (mCollections && mCollections->GetWindow()) {
        const bool isBusiness = IsBusinessView();
        const int32_t right = mCollections->GetWindow()->GetRight();
        StretchStrip(mHome.mStrip.Get(), mHome.mCollectionStart.Get(), right, !isBusiness);
        StretchStrip(mBusiness.mStrip.Get(), mBusiness.mCollectionStart.Get(), right, isBusiness);
        MoveCatalog(right);
        mCollections->Refresh();
    }
    ShowSelectedCollection();
}

void cTSWinProcBuyPanel::ShowSelectedCollection()
{
    if (!mCollections || !mCatalog) return;
    if (nTSCASCore::cITSBinInfo *const collection = mCollections->GetSelectedCollection()) {
        mCatalog->Show();
        mCatalog->ShowCollection(collection);
    } else {
        mCatalog->Hide();
    }
    FinishPage(false);
}

// Selects the object in the catalogue, if it is listed, and takes it up to place it.
bool cTSWinProcBuyPanel::SelectObject(uint32_t guid)
{
    const uint32_t count = mCatalog->GetProductCount();
    for (uint32_t i = 0; i < count; ++i) {
        cITSProduct *const product = mCatalog->GetProductAt(i);
        const cRZAutoRefCount<cIObjectProduct> object = ObjectProductOf(product);
        cITSObjectSelector *const selector = object ? object->GetSelector() : nullptr;
        if (!selector || static_cast<uint32_t>(selector->GetGUID()) != guid) continue;
        mCatalog->SelectProduct(product);
        SelectTool(kPlaceTool, guid, nullptr);
        return true;
    }
    return false;
}

void cTSWinProcBuyPanel::FinishPage(bool isObjectSelected)
{
    Layout();
    if (!mIsToolIdle && !isObjectSelected) SelectTool(kPlaceTool, 0, nullptr);
}

// ---- the buttons -----------------------------------------------------------------------------------------------------

void cTSWinProcBuyPanel::SelectButton(uint32_t button, bool on)
{
    constexpr uint32_t kRadioButton = 3;
    cRZAutoRefCount<cIGZWinBtn> window;
    if (!PanelWindow() || !PanelWindow()->GetChildInterfaceRecursive(button, cIGZWinBtn::kIID, window.AsPPVoid())) return;
    if (window->GetType() != kRadioButton) window->SetType(kRadioButton);
    if (on) window->SetOn();
    else window->SetOff();
}

void cTSWinProcBuyPanel::UpdateSortButtons()
{
    if (!mCatalog) return;
    if (mIsCommunityLot) {
        for (const CommunityButton &community : kCommunityButtons)
            EnableChild(community.mButton, mCatalog->HasCommunitySort(community.mSort, kAllSubsorts));
    } else {
        for (const RoomButton &room : kRoomButtons) EnableChild(room.mButton, mCatalog->HasRoomSort(room.mRoom, kAllSubsorts));
    }
    for (const FunctionPage &page : kFunctionPages) {
        EnableChild(page.mButton, mCatalog->HasFunctionSort(page.mSort, kAllSubsorts));
        UpdateSubsortButtons(page.mSort);
    }
}

void cTSWinProcBuyPanel::UpdateSubsortButtons(int32_t sort)
{
    const FunctionPage *const page = FunctionPageOf(sort);
    if (!mCatalog || !page) return;
    for (const SubsortButton &button : page->mSubsorts)
        if (button.mButton != 0) EnableChild(button.mButton, mCatalog->HasFunctionSort(sort, button.mSubsort));
}

void cTSWinProcBuyPanel::UpdateRoomButtons(int32_t room)
{
    if (!mCatalog) return;
    for (const FunctionPage &page : kFunctionPages) EnableChild(page.mRoomButton, mCatalog->HasRoomSort(room, page.mSort));
}

void cTSWinProcBuyPanel::UpdateCommunityButtons(int32_t sort)
{
    if (!mCatalog) return;
    for (const FunctionPage &page : kFunctionPages)
        EnableChild(page.mCommunityButton, mCatalog->HasCommunitySort(sort, page.mSort));
}

// ---- where an object is listed ---------------------------------------------------------------------------------------

bool cTSWinProcBuyPanel::FindFunctionSort(uint32_t guid, int32_t *sort, int32_t *subsort)
{
    // The usual view of a community lot lists by the community sorts.
    if (mIsCommunityLot && !IsBusinessView()) return false;
    ifaces::cITSObjectDefinition *const definition = FindDefinition(guid);
    return definition && definition->TryGetField(catalog_field::kFunctionSort, sort) &&
           definition->TryGetField(catalog_field::kFunctionSubsort, subsort) && *sort > 0 && *subsort > 0;
}

bool cTSWinProcBuyPanel::FindCommunitySort(uint32_t guid, int32_t *sort, int32_t *function)
{
    ifaces::cITSObjectDefinition *const definition = FindDefinition(guid);
    if (!definition || !definition->TryGetField(catalog_field::kCommunitySort, sort) ||
        !definition->TryGetField(catalog_field::kFunctionSort, function) || *sort <= 0 || *function <= 0)
        return false;
    // An object can be in several; the first of these is taken.
    for (int32_t candidate : {kDining, kOutdoor, kShopping, kStreet, kMiscCommunity}) {
        if ((*sort & candidate) == 0) continue;
        *sort = candidate;
        return true;
    }
    return false;
}
