// What cTSWinProcBuildPanel (src/ui/cTSWinProcBuildPanel.h) shows, by page, category and kind, and the user tools it picks.
// Built /O1 as the game's.
#include "ui/cTSWinProcBuildPanel.h"

#include "cas/cTSBinInfo.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cHitTrackPlayerServices.h" // GetCachedSoundSystem
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesD.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h" // GZCOM
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZVariant.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cITSProductCatalogObjects.h"
#include "ts/cITSProductPartition.h"
#include "ts/cITSProductPatternTerrain.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSUserToolPlopNeighborhoodObject.h" // the error sound's key
#include "ts/cTSUserToolUndoManager.h"
#include "ui/BoolSettings.h"
#include "ui/CatalogProducts.h"
#include "ui/SetRadioButton.h"
#include "ui/cTSMainToolbar.h"
#include "world/WorldCatalog.h"

#include <cstring>

using Window = ifaces::cIGZWin;
using Panel = cTSWinProcBuildPanel;
using Kind = CatalogKind;

namespace {

constexpr int32_t kBusinessView = 2; // cITSMainToolbar::SeasonView
constexpr int32_t kRoofView = 3;     // cITSMainToolbar::View

// Of the catalogue's window: the backdrop's start, and the one for a category without kinds.
constexpr uint32_t kCatalogStart = 0x1001;
constexpr uint32_t kCatalogPlainStart = 0xb7;
constexpr uint32_t kStairsSpacer = 0xb6; // in the stairs' window: how far the backdrop's middle moves

constexpr uint32_t kMsgBrushSizeChanged = 0x4c86bd75; // data 1 the size
constexpr uint32_t kPlaySoundEvent = 1;
constexpr uint32_t kNoSelection = 0xdeadbeef; // for a tool that has no product yet
constexpr uint32_t kGardenPlotGuid = 0xd216baae;
constexpr uint32_t kCurvedPoolDeck = 0xa; // the deck that is dug with a tool of its own

// Values of the build sort and its subsorts (catalog_field::kBuildSort, kBuildSubsort).
constexpr uint32_t kGeneralSort = 1;
constexpr uint32_t kGardenSort = 4;
constexpr uint32_t kOpeningsSort = 8;
constexpr uint32_t kColumnSubsort = 8;
constexpr uint32_t kArchSubsort = 0x200;
constexpr uint32_t kElevatorSubsort = 0x800;
constexpr uint32_t kTallDoorSubsort = 0x100;

// A category: its button in the menu, its window, and the button in that which leads back to the menu.
struct CategoryControls {
    int32_t mCategory;
    uint32_t mMenuButton, mWindow, mBackButton;
};
constexpr CategoryControls kCategories[] = {
    {Panel::kWalls, 0xa100, 0xb100, 0xb110},
    {Panel::kDecksAndFoundations, 0xa200, 0xb200, 0xb210},
    {Panel::kDoorsAndWindows, 0xa300, 0xb300, 0xb310},
    {Panel::kFloors, 0xa400, 0xb400, 0xb410},
    {Panel::kWallCoverings, 0xa500, 0xb500, 0xb510},
    {Panel::kStairs, 0xa600, 0xb600, 0xb610},
    {Panel::kTerrain, 0xa700, 0xb700, 0xb710},
    {Panel::kGarden, 0xa800, 0xb800, 0xb810},
    {Panel::kRoofs, 0xa900, 0xb900, 0xb910},
    {Panel::kMiscellaneous, 0xaa00, 0xba00, 0xba10},
    {Panel::kDriveways, 0xab00, 0xbb00, 0xbb10},
    {Panel::kArchitecture, 0xac00, 0xbc00, 0xbc10},
};

// The buttons in a category's window that show a kind of product.
constexpr uint32_t kHalfWallsButton = 0xb130;
constexpr uint32_t kTallDoorsButton = 0xb370;
constexpr uint32_t kOtherWallsButton = 0xb5a1;
constexpr uint32_t kColumnsButton = 0xba20;
constexpr uint32_t kFireplacesButton = 0xba30;
constexpr uint32_t kPoolsButton = 0xba40;
constexpr uint32_t kFencesButton = 0xba50;
constexpr uint32_t kGatesButton = 0xba60;
constexpr uint32_t kArchesButton = 0xba80;
constexpr uint32_t kElevatorsButton = 0xba90;
constexpr uint32_t kAwningsButton = 0xbaa0;
struct KindButton {
    int32_t mCategory;
    uint32_t mButton;
    Kind mKind;
};
constexpr KindButton kKindButtons[] = {
    {Panel::kWalls, 0xb120, Kind::Walls},
    {Panel::kWalls, kHalfWallsButton, Kind::HalfWalls},
    {Panel::kDoorsAndWindows, 0xb320, Kind::Doors},
    {Panel::kDoorsAndWindows, 0xb330, Kind::TallWindows},
    {Panel::kDoorsAndWindows, 0xb340, Kind::Windows},
    {Panel::kDoorsAndWindows, 0xb350, Kind::Archways},
    {Panel::kDoorsAndWindows, 0xb360, Kind::DoorsAndWindows},
    {Panel::kDoorsAndWindows, kTallDoorsButton, Kind::TallDoors},
    {Panel::kFloors, 0xb420, Kind::StoneFloors},
    {Panel::kFloors, 0xb430, Kind::BrickFloors},
    {Panel::kFloors, 0xb440, Kind::WoodFloors},
    {Panel::kFloors, 0xb450, Kind::CarpetFloors},
    {Panel::kFloors, 0xb470, Kind::LinoleumFloors},
    {Panel::kFloors, 0xb460, Kind::TileFloors},
    {Panel::kFloors, 0xb480, Kind::PouredFloors},
    {Panel::kFloors, 0xb4a0, Kind::FloorPatterns},
    {Panel::kFloors, 0xb490, Kind::OtherFloors},
    {Panel::kWallCoverings, 0xb520, Kind::BrickWalls},
    {Panel::kWallCoverings, 0xb530, Kind::MasonryWalls},
    {Panel::kWallCoverings, 0xb540, Kind::SidingWalls},
    {Panel::kWallCoverings, 0xb550, Kind::PouredWalls},
    {Panel::kWallCoverings, 0xb560, Kind::PaintWalls},
    {Panel::kWallCoverings, 0xb570, Kind::WallpaperWalls},
    {Panel::kWallCoverings, 0xb580, Kind::TileWalls},
    {Panel::kWallCoverings, 0xb590, Kind::PanelingWalls},
    {Panel::kWallCoverings, 0xb5a0, Kind::WallPatterns},
    {Panel::kWallCoverings, kOtherWallsButton, Kind::OtherWalls},
    {Panel::kStairs, 0xb630, Kind::StairObjects},
    {Panel::kStairs, 0xb640, Kind::ModularStairs},
    {Panel::kTerrain, 0xb720, Kind::TerrainBrushes},
    {Panel::kTerrain, 0xb730, Kind::TerrainPaints},
    {Panel::kTerrain, 0xb740, Panel::kWater},
    {Panel::kGarden, 0xb820, Kind::Trees},
    {Panel::kGarden, 0xb830, Kind::Shrubs},
    {Panel::kGarden, 0xb840, Kind::Flowers},
    {Panel::kGarden, 0xb860, Kind::ApartmentTools},
    {Panel::kGarden, 0xb850, Kind::Garden},
    {Panel::kRoofs, 0xb920, Kind::Roofs},
    {Panel::kRoofs, 0xb930, Kind::RoofPatterns},
    {Panel::kRoofs, 0xb940, Kind::MansardToDiagonalRoofs},
    {Panel::kRoofs, 0xb950, Panel::kAutoRoof},
    {Panel::kRoofs, Panel::kRoofAngleButton, Panel::kRoofAngle},
    {Panel::kMiscellaneous, kColumnsButton, Kind::Columns},
    {Panel::kMiscellaneous, kFireplacesButton, Kind::Fireplaces},
    {Panel::kMiscellaneous, kPoolsButton, Kind::Pools},
    {Panel::kMiscellaneous, kFencesButton, Kind::FencesAndArches},
    {Panel::kMiscellaneous, kGatesButton, Kind::Gates},
    {Panel::kMiscellaneous, 0xba70, Kind::TallColumns},
    {Panel::kMiscellaneous, kArchesButton, Kind::ArchObjects},
    {Panel::kMiscellaneous, kElevatorsButton, Kind::Elevators},
    {Panel::kMiscellaneous, kAwningsButton, Kind::Awnings},
};

// The kinds that can be picked without a product.
struct ToolOfKind {
    Kind mKind;
    uint32_t mTool;
};
constexpr ToolOfKind kToolsOfKinds[] = {
    {Kind::Fireplaces, Panel::kFireplaceTool},
    {Panel::kSelectObject, Panel::kObjectTool},
    {Panel::kStairsRailing, Panel::kStairsRailingTool},
    {Panel::kEyedropper, Panel::kEyedropperTool},
    {Panel::kObjectDesign, Panel::kObjectDesignTool},
    {Kind::Elevators, Panel::kElevatorTool},
    {Panel::kObjectForSale, Panel::kObjectForSaleTool},
    {Panel::kSledgehammer, Panel::kSledgehammerTool},
    {Panel::kFlattenLot, Panel::kFlattenLotTool},
    {Panel::kRoofAngle, Panel::kRoofAngleTool},
};

// The tools with a button that stays pressed while they are in use.
struct ToolButton {
    uint32_t mButton;
    Kind mKind;
};
constexpr ToolButton kToolButtons[] = {
    {Panel::kSelectObjectButton, Panel::kSelectObject},
    {Panel::kEyedropperButton, Panel::kEyedropper},
    {Panel::kSledgehammerButton, Panel::kSledgehammer},
    {Panel::kObjectDesignButton, Panel::kObjectDesign},
    {Panel::kStairsRailingButton, Panel::kStairsRailing},
};

// The automatic roofs' buttons, and what the tool is given for them.
// By the script's captions: hipped, short gabled, remove the roofs, short and hipped mix, tall and short mix, floor
// tiled.
struct AutoRoofButton {
    uint32_t mButton, mShape;
};
constexpr AutoRoofButton kAutoRoofButtons[] = {
    {0xc100, 2}, {0xc200, 4}, {0xc300, 0}, {0xc500, 6}, {0xc600, 8}, {0xc700, 0xa},
};

// Where the panel has an object of a build sort and subsort.
struct ObjectPlace {
    uint32_t mSort, mSubsort;
    int32_t mCategory;
    Kind mKind;
    bool mIsInBusinessView = true;
};
constexpr ObjectPlace kObjectPlaces[] = {
    {kGeneralSort, kColumnSubsort, Panel::kMiscellaneous, Kind::Columns},
    {kGeneralSort, 0x20, Panel::kStairs, Kind::StairObjects, false},
    {kGeneralSort, 0x40, Panel::kMiscellaneous, Kind::Pools, false},
    {kGeneralSort, 0x100, Panel::kMiscellaneous, Kind::TallColumns},
    {kGeneralSort, kArchSubsort, Panel::kMiscellaneous, Kind::ArchObjects},
    {kGeneralSort, 0x400, Panel::kDriveways, Kind::Driveways, false},
    {kGeneralSort, 0x1000, Panel::kArchitecture, Kind::ArchitecturalObjects},
    {kGardenSort, 1, Panel::kGarden, Kind::Trees},
    {kGardenSort, 2, Panel::kGarden, Kind::Shrubs},
    {kGardenSort, 4, Panel::kGarden, Kind::Flowers},
    {kGardenSort, 0x10, Panel::kGarden, Kind::ApartmentTools},
    {kOpeningsSort, 1, Panel::kDoorsAndWindows, Kind::Doors},
    {kOpeningsSort, 2, Panel::kDoorsAndWindows, Kind::TallWindows},
    {kOpeningsSort, 4, Panel::kDoorsAndWindows, Kind::Windows},
    {kOpeningsSort, 8, Panel::kMiscellaneous, Kind::Gates},
    {kOpeningsSort, 0x10, Panel::kDoorsAndWindows, Kind::Archways},
    {kOpeningsSort, kTallDoorSubsort, Panel::kDoorsAndWindows, Kind::TallDoors},
};

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
bool IsBusinessView() { return Toolbar()->SeasonView() == kBusinessView; }
cITSCatalog *Catalog() { return TSGlobals() ? TSGlobals()->GetCatalog() : nullptr; }
bool HasAwnings() { return Catalog() && Catalog()->GetAwningCount() > 0; }
bool HasHalfWalls() { return Catalog() && Catalog()->GetHalfWallCount() > 0; }

// The product as one of a kind; null for any other.
template <class T> cRZAutoRefCount<T> ProductAs(cITSProduct *product)
{
    cRZAutoRefCount<T> as;
    if (!product->QueryInterface(T::kIid, as.AsPPVoid())) as = nullptr;
    return as;
}

// Gives the main toolbar a tool, and what it is to place.
void PickTool(uint32_t tool) { Toolbar()->SelectBuildTool(tool, nullptr); }
void PickTool(uint32_t tool, uint32_t id)
{
    const cRZAutoRefCount<cRZVariant> argument(new cRZVariant);
    argument->SetValUint32(id);
    Toolbar()->SelectBuildTool(tool, argument.Get());
}
void PickTool(uint32_t tool, const char *name)
{
    const cRZAutoRefCount<cRZVariant> argument(new cRZVariant);
    argument->SetValVoidPtr(const_cast<char *>(name));
    Toolbar()->SelectBuildTool(tool, argument.Get());
}

void PlaceBeside(Window *window, Window *left) { window->MoveTo(left->GetRight(), window->GetTop()); }

// Stretches the backdrop's middle up to the right side of `content`; hides it when there is nothing to stretch over.
void StretchTo(Window *middle, Window *content, bool isShown)
{
    if (content->GetRight() <= middle->GetLeft()) {
        middle->Hide();
        return;
    }
    if (isShown) middle->SetVisible(true);
    middle->SetWidth(content->GetRight() - middle->GetLeft());
}

} // namespace

// What a dormitory, an apartment and an apartment building take away from the build mode.
struct cTSWinProcBuildPanel::Restrictions {
    bool mIsDormitory = false;
    bool mIsApartment = false;
    bool mIsApartmentBuilding = false;

    Restrictions()
    {
        ReadBoolSetting("dormSpecificToolsDisabled", &mIsDormitory);
        ReadBoolSetting("aptSubLotSpecificToolsDisabled", &mIsApartment);
        ReadBoolSetting("aptBaseLotSpecificToolsDisabled", &mIsApartmentBuilding);
    }
    bool IsAnyApartment() const { return mIsApartment || mIsApartmentBuilding; }
};

// ---- the controls ----------------------------------------------------------------------------------------------------

void cTSWinProcBuildPanel::ShowChild(uint32_t id, bool shown) { SetChildFlagNotify(PanelWindow(), id, shown, false); }
void cTSWinProcBuildPanel::EnableChild(uint32_t id, bool enabled) { SetWindowEnabled(PanelWindow(), id, enabled); }
void cTSWinProcBuildPanel::PressButton(uint32_t id, bool pressed) { FindChildAndSetEnabled(PanelWindow(), id, pressed); }
void cTSWinProcBuildPanel::SelectButton(uint32_t id, bool selected) { SetRadioButton(PanelWindow(), id, selected); }

void cTSWinProcBuildPanel::ShowCatalogStart(bool isPlain)
{
    if (!mCatalog || !mCatalog->GetWindow()) return;
    SetChildFlagNotify(mCatalog->GetWindow(), kCatalogStart, !isPlain, false);
    SetChildFlagNotify(mCatalog->GetWindow(), kCatalogPlainStart, isPlain, false);
}

void cTSWinProcBuildPanel::UpdateLayout()
{
    if (!PanelWindow() || !mCatalog) return;
    const bool isBusinessView = IsBusinessView();
    if (mCategory == kRoofs && (mKind == kAutoRoof || mKind == kRoofAngle) && mPage == kToolsPage) {
        if (mEnd) mEnd->Hide();
        return;
    }

    PlaceEnd(mEnd.Get(), mMiddle.Get());
    PlaceEnd(mBusinessEnd.Get(), mBusinessMiddle.Get());

    Window *const end = isBusinessView ? mBusinessEnd.Get() : mEnd.Get();
    Window *const last = mCatalog->IsVisible() ? mCatalog->GetWindow() : end;
    if (last) PanelWindow()->SetWidth(last->GetRight());
    if (end) end->SetFlag(1, !mCatalog->IsVisible());
}

// The backdrop's end goes where its middle ends, or would begin when that is hidden.
void cTSWinProcBuildPanel::PlaceEnd(Window *end, Window *middle)
{
    if (end && middle) end->MoveTo(middle->IsVisible() ? middle->GetRight() : middle->GetLeft(), end->GetTop());
}

// ---- the pages -------------------------------------------------------------------------------------------------------

void cTSWinProcBuildPanel::ShowPage(int32_t page, bool selectTool, bool showMenu)
{
    const Restrictions restrictions;
    EnableChild(kEyedropperButton, !restrictions.mIsDormitory);
    EnableChild(kSledgehammerButton, !restrictions.mIsDormitory);

    const bool isBusinessView = IsBusinessView();
    mPage = isBusinessView && page == kCollectionsPage ? kToolsPage : page;
    const bool showsTools = mPage == kToolsPage;
    const bool showsCollections = mPage == kCollectionsPage;
    ShowChild(kToolsPageButton, true);
    ShowChild(kCollectionsPageButton, true);
    EnableChild(kCollectionsPageButton, !restrictions.mIsDormitory && !isBusinessView);
    SelectButton(kToolsPageButton, showsTools);
    SelectButton(kCollectionsPageButton, showsCollections);

    ShowChild(kMiddle, !isBusinessView);
    ShowChild(kEnd, !isBusinessView);
    ShowChild(kBusinessMiddle, isBusinessView);
    ShowChild(kBusinessEnd, isBusinessView);
    ShowChild(kToolsStart, showsTools && !isBusinessView);
    ShowChild(kPlainStart, false);
    ShowChild(kCollectionsStart, showsCollections && !isBusinessView);
    ShowChild(kBusinessToolsStart, showsTools && isBusinessView);
    ShowChild(kBusinessPlainStart, false);
    ShowChild(kBusinessCollectionsStart, showsCollections && isBusinessView);
    ShowChild(kToolsWindow, showsTools);
    ShowChild(kCollectionsWindow, showsCollections);
    ShowChild(kAutoRoofControls, false);
    ShowChild(kRoofAngleControls, false);
    ShowCatalogStart(false);
    EnableChild(kOtherWallsButton, mCatalog && mCatalog->HasKind(Kind::OtherWalls));

    if (showsCollections) {
        ShowCollections();
    } else if (showsTools) {
        const bool isInBusinessView = mCategory == kDoorsAndWindows || mCategory == kGarden || mCategory == kMiscellaneous;
        const bool keepsCategory = !showMenu && (!isBusinessView || isInBusinessView);
        ShowCategory(keepsCategory ? mCategory : kNoCategory, kNoKind, {}, 0);
        EnableMenuButtons(restrictions, isBusinessView);
    }
    if (selectTool) SelectTool(kSelectObject);
}

void cTSWinProcBuildPanel::EnableMenuButtons(const Restrictions &restrictions, bool isBusinessView)
{
    const bool isDormitory = restrictions.mIsDormitory;
    const bool isAnyApartment = restrictions.IsAnyApartment();
    const bool isWholeHome = !isDormitory && !isBusinessView && !isAnyApartment;
    const auto has = [this](uint32_t sort, uint32_t subsort) { return mCatalog && mCatalog->HasBuildSort(sort, subsort); };
    EnableChild(0xa100, isWholeHome);
    EnableChild(0xa200, isWholeHome);
    EnableChild(0xa300, !isDormitory && !isAnyApartment);
    EnableChild(0xa400, !isBusinessView);
    EnableChild(0xa500, !isBusinessView);
    EnableChild(0xa600, isWholeHome);
    EnableChild(0xa700, !isBusinessView && !restrictions.mIsApartment);
    EnableChild(0xa900, isWholeHome);
    EnableChild(0xaa00, !isDormitory);
    EnableChild(0xab00, isWholeHome && has(0xb, 0x400));
    EnableChild(0xac00, isWholeHome);

    const bool hasAwnings = HasAwnings();
    const bool hasElevators = has(kGeneralSort, kElevatorSubsort);
    EnableChild(kFencesButton, !isAnyApartment);
    EnableChild(kGatesButton, !isAnyApartment);
    EnableChild(kElevatorsButton, hasElevators && !isAnyApartment);
    EnableChild(kAwningsButton, hasAwnings && !restrictions.mIsApartment);
    EnableChild(kPoolsButton, !restrictions.mIsApartment);
}

void cTSWinProcBuildPanel::ShowCollections()
{
    const bool isBusinessView = IsBusinessView();
    if (mCollections && mCollections->GetWindow()) {
        Window *const grid = mCollections->GetWindow();
        if (mMiddle) {
            if (mCollectionsStart) PlaceBeside(mMiddle.Get(), mCollectionsStart.Get());
            if (mBusinessCollectionsStart) PlaceBeside(mBusinessMiddle.Get(), mBusinessCollectionsStart.Get());
            if (mToolsStart) mToolsStart->Hide();
            if (mPlainStart) mPlainStart->Hide();
            StretchTo(mMiddle.Get(), grid, !isBusinessView);
            StretchTo(mBusinessMiddle.Get(), grid, isBusinessView);
        }
        if (mCatalog && mCatalog->GetWindow()) PlaceBeside(mCatalog->GetWindow(), grid);
        mCollections->Refresh();
    }
    OnCollectionSelected();
}

void cTSWinProcBuildPanel::OnCollectionSelected()
{
    if (!mCollections || !mCatalog) return;
    if (auto *const collection = mCollections->GetSelectedCollection()) {
        mCatalog->Show();
        mCatalog->ShowCollection(collection);
    } else {
        mCatalog->Hide();
    }
    UpdateLayout();
    SelectTool(kSelectObject);
}

// ---- the categories --------------------------------------------------------------------------------------------------

void cTSWinProcBuildPanel::ShowCategory(int32_t category, Kind kind, ProductKey key, uint32_t guid)
{
    mCategory = category;
    ShowChild(kMenuWindow, mCategory == kNoCategory);
    ShowChild(kToolsPageButton, mCategory == kNoCategory);
    if (auto *const tools = static_cast<Window *>(PanelWindow()->GetChildWindowFromIDRecursive(kToolsWindow))) {
        LayOutCategory(tools);
        if (mCatalog && mCatalog->GetWindow()) PlaceBeside(mCatalog->GetWindow(), tools);
    }
    if (mCatalog) mCatalog->Hide();
    for (const CategoryControls &each : kCategories) ShowChild(each.mWindow, mCategory == each.mCategory);

    if (kind != kNoKind) {
        ShowKind(kind, key, guid);
    } else if (LastKind() != kNoKind) {
        ShowKind(LastKind(), {}, 0);
    }
    UpdateLayout();
}

// Fits the tools' window and the backdrop to the window of the category, or of the menu.
void cTSWinProcBuildPanel::LayOutCategory(Window *tools)
{
    auto *page = mCategory == kNoCategory ? PanelWindow()->GetChildWindowFromIDRecursive(kMenuWindow) : nullptr;
    for (const CategoryControls &each : kCategories)
        if (mCategory == each.mCategory) page = tools->GetChildWindowFromIDRecursive(each.mWindow);
    if (!page) return;
    tools->SetWidth(static_cast<Window *>(page)->GetRight());

    const bool isBusinessView = IsBusinessView();
    const bool isPlain = mCategory == kDecksAndFoundations || mCategory == kDriveways || mCategory == kArchitecture;
    ShowChild(kToolsStart, !isPlain && !isBusinessView);
    ShowChild(kPlainStart, isPlain && !isBusinessView);
    ShowChild(kBusinessToolsStart, !isPlain && isBusinessView);
    ShowChild(kBusinessPlainStart, isPlain && isBusinessView);
    ShowCatalogStart(isPlain);
    if (!mMiddle) return;
    if (isPlain) {
        mMiddle->Hide();
        mBusinessMiddle->Hide();
        return;
    }

    if (mToolsStart) {
        PlaceBeside(mMiddle.Get(), mToolsStart.Get());
        mToolsStart->SetVisible(true);
    }
    // ORIGINAL-BUG: 0x634fc3 puts the business view's middle beside the other view's start.
    if (mBusinessToolsStart) PlaceBeside(mBusinessMiddle.Get(), mToolsStart.Get());
    if (mCategory == kStairs) {
        if (auto *const spacer = static_cast<Window *>(static_cast<Window *>(page)->GetChildWindowFromIDRecursive(kStairsSpacer))) {
            mMiddle->MoveBy(spacer->GetWidth(), 0);
            mBusinessMiddle->MoveBy(spacer->GetWidth(), 0);
        }
    }
    StretchTo(mMiddle.Get(), tools, !isBusinessView);
    StretchTo(mBusinessMiddle.Get(), tools, isBusinessView);
}

// The kind that was last shown in the category; kNoKind for the menu.
Kind cTSWinProcBuildPanel::LastKind() const
{
    switch (mCategory) {
    case kWalls: return mWallKind;
    case kDecksAndFoundations: return Kind::DecksAndFoundations;
    case kDoorsAndWindows: return mDoorKind;
    case kFloors: return mFloorKind;
    case kWallCoverings: return mWallCoveringKind;
    case kStairs: return mStairsKind;
    case kTerrain: return mTerrainKind;
    case kGarden: return mGardenKind;
    case kRoofs: return mRoofKind;
    case kMiscellaneous: return mMiscellaneousKind;
    case kDriveways: return Kind::Driveways;
    case kArchitecture: return Kind::ArchitecturalObjects;
    default: return kNoKind;
    }
}

// ---- the kinds -------------------------------------------------------------------------------------------------------

bool __cdecl cTSWinProcBuildPanel::IsHiddenInBusinessView(Kind kind)
{
    return kind == Kind::Fireplaces || kind == Kind::FencesAndArches || kind == Kind::Gates || kind == Kind::Pools ||
           kind == Kind::Elevators || kind == Kind::Awnings;
}

void cTSWinProcBuildPanel::EnableMiscellaneousButtons(bool isBusinessView)
{
    const Restrictions restrictions;
    const bool isAnyApartment = restrictions.IsAnyApartment();
    const auto has = [this](uint32_t subsort) { return mCatalog && mCatalog->HasBuildSort(kGeneralSort, subsort); };
    EnableChild(kPoolsButton, !isBusinessView && !restrictions.mIsApartment);
    EnableChild(kFireplacesButton, !isBusinessView && !restrictions.mIsApartment);
    EnableChild(kFencesButton, !isBusinessView && !isAnyApartment);
    EnableChild(kGatesButton, !isBusinessView && !isAnyApartment);
    EnableChild(kAwningsButton, !isBusinessView && HasAwnings() && !restrictions.mIsApartment);
    EnableChild(kElevatorsButton, !isBusinessView && has(kElevatorSubsort) && !isAnyApartment);
    EnableChild(kColumnsButton, has(kColumnSubsort));
    EnableChild(kArchesButton, has(kArchSubsort) && !restrictions.mIsApartment);
}

void cTSWinProcBuildPanel::ShowKind(Kind kind, ProductKey key, uint32_t guid)
{
    if (mCategory == kNoCategory) {
        UpdateLayout();
        return;
    }
    mKind = kind;
    switch (mCategory) {
    case kWalls:
        mWallKind = kind;
        EnableChild(kHalfWallsButton, mCatalog && HasHalfWalls());
        break;
    case kDoorsAndWindows:
        mDoorKind = kind;
        EnableChild(kTallDoorsButton, mCatalog && mCatalog->HasBuildSort(kOpeningsSort, kTallDoorSubsort));
        break;
    case kFloors: mFloorKind = kind; break;
    case kWallCoverings: mWallCoveringKind = kind; break;
    case kStairs: mStairsKind = kind; break;
    case kTerrain: mTerrainKind = kind; break;
    case kGarden: mGardenKind = kind; break;
    case kRoofs: mRoofKind = kind; break;
    case kMiscellaneous:
        if (IsBusinessView() && IsHiddenInBusinessView(kind)) kind = Kind::Columns; // mKind stays the one asked for
        mMiscellaneousKind = kind;
        EnableMiscellaneousButtons(IsBusinessView());
        break;
    default: break;
    }
    for (const KindButton &each : kKindButtons)
        if (each.mCategory == mCategory) SelectButton(each.mButton, each.mKind == kind);
    if (mCategory == kTerrain) {
        SelectButton(kFlattenLotButton, false);
        if (PanelWindow()) ShowChild(kBrushSizeControls, false);
    }

    if (mCatalog) {
        mCatalog->Hide();
        mCatalog->SetExpandable(kind != Kind::ArchitecturalObjects);
        if (kind == kAutoRoof || kind == kRoofAngle) {
            ShowRoofControls(kind);
        } else {
            ShowProducts(kind, key, guid);
        }
    }
    UpdateLayout();
}

// Fills the catalogue's grid and takes up the tool of the product that ShowKind is asked for.
void cTSWinProcBuildPanel::ShowProducts(Kind kind, ProductKey key, uint32_t guid)
{
    ShowChild(kAutoRoofControls, false);
    ShowChild(kRoofAngleControls, false);
    LeaveRoofView();
    mCatalog->Show();
    mCatalog->ShowKind(kind);

    int32_t index = FindProduct(kind, key, guid);
    if (index < 0 && kind == Kind::RoofPatterns) {
        if (Toolbar()) {
            PickTool(kRoofPatternTool, kNoSelection);
        } else {
            SelectTool(kSelectObject);
        }
        return;
    }
    // UNKNOWN: why the fifth of the roofs is the first choice of 0x6357af.
    if (index < 0) index = kind == Kind::Roofs ? 4 : 0;
    if (cITSProduct *const product = mCatalog->GetProductAt(static_cast<uint32_t>(index))) {
        SelectProduct(product);
        mCatalog->SelectProduct(product);
    } else {
        SelectTool(kSelectObject);
    }
}

// The controls that the two roof tools have in place of products.
void cTSWinProcBuildPanel::ShowRoofControls(Kind kind)
{
    const auto find = [this](uint32_t id) {
        return static_cast<Window *>(PanelWindow()->GetChildWindowFromIDRecursive(id));
    };
    Window *const autoRoof = find(kAutoRoofControls);
    Window *const roofAngle = find(kRoofAngleControls);
    Window *const tools = find(kToolsWindow);
    if (roofAngle) roofAngle->Hide();
    if (autoRoof) autoRoof->Hide();
    Window *const controls = kind == kAutoRoof ? autoRoof : roofAngle;
    if (!tools || !controls) return;

    if (kind == kRoofAngle) As<Window>(mAngleSlider->GetWindow())->SetFlag(2, true);
    controls->MoveTo(tools->GetRight(), tools->GetTop());
    controls->SetVisible(true);
    PanelWindow()->SetWidth(controls->GetRight());
    if (kind == kAutoRoof) {
        if (Toolbar()) PickTool(kAutoRoofTool, kNoSelection);
    } else {
        SelectTool(kRoofAngle);
        EnterRoofView();
        UpdateRoofAngle();
    }
}

uint32_t cTSWinProcBuildPanel::GuidOf(cITSProductObject *object)
{
    return static_cast<uint32_t>(object->GetSelector()->GetGUID());
}

// The place in the grid of what ShowKind's `key` and `guid` ask for, -1 when it isn't there.
int32_t cTSWinProcBuildPanel::FindProduct(Kind kind, ProductKey key, uint32_t guid)
{
    const auto findIf = [this](auto isIt) -> int32_t {
        const uint32_t count = mCatalog->GetProductCount();
        for (uint32_t i = 0; i < count; ++i) {
            cITSProduct *const product = mCatalog->GetProductAt(i);
            if (product && isIt(product)) return static_cast<int32_t>(i);
        }
        return -1;
    };

    if (key.mData) {
        const bool isPattern = kind == Kind::WallPatterns || kind == Kind::FloorPatterns ||
                               (kind >= Kind::BrickWalls && kind <= Kind::OtherFloors);
        if (isPattern) {
            return findIf([name = key.mName](cITSProduct *product) {
                const auto pattern = ProductAs<cITSProductPattern>(product);
                return pattern && std::strcmp(pattern->GetPatternName(), name) == 0;
            });
        }
        if (kind == Kind::FencesAndArches || kind == Kind::HalfWalls || kind == Kind::ApartmentTools) {
            return findIf([id = key.mId](cITSProduct *product) {
                const auto partition = ProductAs<cITSProductPartition>(product);
                return partition && partition->GetPartitionId() == id;
            });
        }
        if (kind == Kind::Awnings) {
            return findIf([id = key.mId](cITSProduct *product) {
                const auto awning = ProductAs<cITSProductAwning>(product);
                return awning && awning->GetAwningId() == id;
            });
        }
        return -1;
    }
    if (guid == 0) return -1;

    // The object itself, or the stairs or the fireplace that are made of it.
    return findIf([guid](cITSProduct *product) {
        if (const auto object = ProductAs<cITSProductObject>(product))
            return object->GetSelector() && GuidOf(object.Get()) == guid;
        if (const auto stairs = ProductAs<cITSProductModularStairs>(product)) {
            return stairs->GetObjectGuid(StairPiece::TopStep) == guid || stairs->GetObjectGuid(StairPiece::Step) == guid ||
                   stairs->GetObjectGuid(StairPiece::BottomStep) == guid;
        }
        const auto fireplace = ProductAs<cITSProductFireplace>(product);
        if (!fireplace || !fireplace->GetMantleObjectName()) return false;
        ifaces::GscObjectDefTable *const objects = TSGlobals()->GetObjectDefTable();
        if (!objects) return false;
        auto *const mantle = static_cast<cITSObjectSelector *>(objects->SelectByName(fireplace->GetMantleObjectName()));
        return mantle && static_cast<uint32_t>(mantle->GetGUID()) == guid;
    });
}

bool cTSWinProcBuildPanel::FindProductKind(uint32_t tool, uint32_t *guid, ProductKey *key, int32_t *category, Kind *kind)
{
    const bool isBusinessView = IsBusinessView();
    const auto place = [=](int32_t itsCategory, Kind itsKind) {
        *category = itsCategory;
        *kind = itsKind;
        return true;
    };
    switch (tool) {
    // By the key.
    case kWallTool:
        *guid = 0;
        if (worldcatalog::IsKind3(&key->mId)) return place(kWalls, Kind::HalfWalls);
        if (worldcatalog::FenceDividesRoomKind1(&key->mId)) return place(kGarden, Kind::ApartmentTools);
        return place(kMiscellaneous, Kind::FencesAndArches);
    case kWallpaperTool:
        *guid = 0;
        return place(kWallCoverings, Kind::WallPatterns);
    case kFloorPatternTool:
        *guid = 0;
        return place(kFloors, Kind::FloorPatterns);
    case kGardenPlotTool:
        return place(kGarden, Kind::ApartmentTools);
    case kAwningTool:
        return !isBusinessView && place(kMiscellaneous, Kind::Awnings);

    // By the object.
    case kFireplaceTool:
        *key = {};
        return !isBusinessView && place(kMiscellaneous, Kind::Fireplaces);
    case kModularStairsTool:
        *key = {};
        return !isBusinessView && place(kStairs, Kind::ModularStairs);
    case kElevatorTool:
        *key = {};
        return !isBusinessView && place(kMiscellaneous, Kind::Elevators);
    case kObjectTool: {
        if (*guid == 0) return false;
        *key = {};
        ifaces::GscObjectDefTable *const objects = TSGlobals() ? TSGlobals()->GetObjectDefTable() : nullptr;
        auto *const selector = objects ? static_cast<cITSObjectSelector *>(objects->FindRecord(*guid)) : nullptr;
        ifaces::cITSObjectDefinition *const definition = selector ? selector->GetDefinition() : nullptr;
        int32_t sort = 0;
        int32_t subsort = 0;
        if (!definition || !definition->TryGetField(catalog_field::kBuildSort, &sort) ||
            !definition->TryGetField(catalog_field::kBuildSubsort, &subsort))
            return false;
        for (const ObjectPlace &each : kObjectPlaces)
            if (each.mSort == static_cast<uint32_t>(sort) && each.mSubsort == static_cast<uint32_t>(subsort))
                return (each.mIsInBusinessView || !isBusinessView) && place(each.mCategory, each.mKind);
        return false;
    }
    default:
        return false;
    }
}

// ---- the tools -------------------------------------------------------------------------------------------------------

void cTSWinProcBuildPanel::EnterRoofView()
{
    mViewBeforeRoof = Toolbar()->View();
    Toolbar()->SetView(kRoofView);
}

void cTSWinProcBuildPanel::LeaveRoofView()
{
    if (mViewBeforeRoof < 0) return;
    // ORIGINAL-BUG: 0x63341c asks for the view there is now and sets that, so the one before the roofs never comes back.
    mViewBeforeRoof = Toolbar()->View();
    Toolbar()->SetView(mViewBeforeRoof);
}

void cTSWinProcBuildPanel::SelectTool(Kind kind)
{
    if (!Toolbar() || Toolbar()->PanelMode() != cITSMainToolbar::kBuildMode) return;
    for (const ToolButton &each : kToolButtons) SelectButton(each.mButton, each.mKind == kind);
    if (kind == kStairsRailing) {
        for (const KindButton &each : kKindButtons)
            if (each.mCategory == kStairs) SelectButton(each.mButton, false);
    }
    for (const ToolOfKind &each : kToolsOfKinds)
        if (each.mKind == kind) PickTool(each.mTool);
}

void cTSWinProcBuildPanel::SetBrushSize(int32_t size)
{
    if (PanelWindow()) ShowChild(kBrushSizeControls, true);
    if (mKind == Kind::TerrainPaints) mTerrainPaintSize = size;
    if (mKind == kWater) mWaterBrushSize = size;
    if (mKind == Kind::TerrainBrushes) mTerrainBrushSize = size;
    if (PanelWindow()) {
        PressButton(kSmallBrushButton, size == kSmallBrush);
        PressButton(kMediumBrushButton, size == kMediumBrush);
        PressButton(kLargeBrushButton, size == kLargeBrush);
    }

    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    if (!server) return;
    cRZAutoRefCount<cIGZMessage2Standard> message;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cGZMessageServer2::kStandardMessageClsid, cIGZMessage2Standard::kIid,
                                                      message.AsPPVoid())))
        return;
    message->SetType(kMsgBrushSizeChanged);
    message->SetData1(static_cast<uint32_t>(size));
    server->MessagePost(message.Get(), false);
}

void cTSWinProcBuildPanel::SelectProduct(cITSProduct *product)
{
    if (!product) return;
    for (const ToolButton &each : kToolButtons) SelectButton(each.mButton, false);
    if (!Toolbar()) return;
    if (mPage == kCollectionsPage) SelectCollectedProduct(product);
    if (mPage == kToolsPage) SelectProductOfKind(product);
}

// A collection has objects and patterns of every kind. Of the objects only those can be placed that the kind of lot has a
// use for and the family can pay for.
void cTSWinProcBuildPanel::SelectCollectedProduct(cITSProduct *product)
{
    if (const auto object = ProductAs<cITSProductObject>(product)) {
        const bool isBusinessView = IsBusinessView();
        const bool isOffered = CanAfford(product, isBusinessView) &&
                               (mIsForCommunityLot ? IsForCommunityLots(product) || isBusinessView : IsForHomes(product));
        if (isOffered) {
            PickTool(kObjectTool, GuidOf(object.Get()));
            return;
        }
        if (cIGZSndSys *const sound = GetCachedSoundSystem()) sound->PostEvent(kPlaySoundEvent, ts2_rva_10de540, 0, 0, 0);
        SelectTool(kSelectObject);
    } else if (const auto pattern = ProductAs<cITSProductPattern>(product)) {
        if (pattern->GetPatternType() == PatternType::Wall) PickTool(kWallpaperTool, pattern->GetPatternName());
        if (pattern->GetPatternType() == PatternType::Floor) PickTool(kFloorPatternTool, pattern->GetPatternName());
    }
}

void cTSWinProcBuildPanel::SelectProductOfKind(cITSProduct *product)
{
    switch (mKind) {
    case Kind::Walls:
    case Kind::HalfWalls:
    case Kind::FencesAndArches:
        if (const auto partition = ProductAs<cITSProductPartition>(product)) PickTool(kWallTool, partition->GetGuid());
        break;

    case Kind::WallPatterns:
    case Kind::BrickWalls:
    case Kind::MasonryWalls:
    case Kind::SidingWalls:
    case Kind::PouredWalls:
    case Kind::PaintWalls:
    case Kind::WallpaperWalls:
    case Kind::TileWalls:
    case Kind::PanelingWalls:
    case Kind::OtherWalls:
        if (const auto pattern = ProductAs<cITSProductPattern>(product)) PickTool(kWallpaperTool, pattern->GetPatternName());
        break;

    case Kind::FloorPatterns:
    case Kind::StoneFloors:
    case Kind::BrickFloors:
    case Kind::WoodFloors:
    case Kind::CarpetFloors:
    case Kind::LinoleumFloors:
    case Kind::TileFloors:
    case Kind::PouredFloors:
    case Kind::OtherFloors:
        if (const auto pattern = ProductAs<cITSProductPattern>(product))
            PickTool(kFloorPatternTool, pattern->GetPatternName());
        break;

    case Kind::Doors:
    case Kind::StairObjects:
    case Kind::Columns:
    case Kind::TallWindows:
    case Kind::Windows:
    case Kind::Gates:
    case Kind::Archways:
    case Kind::DoorsAndWindows:
    case Kind::Trees:
    case Kind::Shrubs:
    case Kind::Flowers:
    case Kind::Garden:
    case Kind::TallColumns:
    case Kind::ArchObjects:
    case Kind::TallDoors:
    case Kind::Driveways:
    case Kind::ArchitecturalObjects:
        if (const auto object = ProductAs<cITSProductObject>(product)) {
            const uint32_t guid = GuidOf(object.Get());
            PickTool(guid == kGardenPlotGuid && !IsBusinessView() ? kGardenPlotTool : kObjectTool, guid);
        }
        break;

    case Kind::Fireplaces:
        if (const auto fireplace = ProductAs<cITSProductFireplace>(product))
            PickTool(kFireplaceTool, fireplace->GetFireplaceId());
        break;
    case Kind::ModularStairs:
        if (const auto stairs = ProductAs<cITSProductModularStairs>(product)) PickTool(kModularStairsTool, stairs->GetGuid());
        break;
    case Kind::DecksAndFoundations:
        if (const auto deck = ProductAs<cITSProductDeckFoundation>(product)) PickTool(kDeckFoundationTool, deck->GetGuid());
        break;
    case Kind::Pools: // the pools are decks, and there are the objects that go with them
        if (const auto deck = ProductAs<cITSProductDeckFoundation>(product)) {
            PickTool(deck->GetGuid() == kCurvedPoolDeck ? kCurvedPoolTool : kDeckFoundationTool, deck->GetGuid());
        } else if (const auto object = ProductAs<cITSProductObject>(product)) {
            PickTool(kObjectTool, GuidOf(object.Get()));
        }
        break;
    case Kind::Elevators:
        if (const auto object = ProductAs<cITSProductObject>(product))
            PickTool(kElevatorTool, static_cast<uint32_t>(object->GetSelector()->GetMaster()->GetGUID()));
        break;
    case Kind::Awnings:
        if (const auto awning = ProductAs<cITSProductAwning>(product)) PickTool(kAwningTool, awning->GetAwningId());
        break;

    case Kind::Roofs:
    case Kind::MansardToDiagonalRoofs:
        if (const auto roof = ProductAs<cITSProductRoof>(product)) PickTool(kRoofTool, roof->GetRoofId());
        break;
    case Kind::RoofPatterns:
        if (const auto pattern = ProductAs<cITSProductRoofPattern>(product))
            PickTool(kRoofPatternTool, pattern->GetRoofPatternId());
        break;

    case Kind::TerrainPaints:
    case Kind::TerrainBrushes:
    case kWater:
        SelectTerrainProduct(product);
        break;
    case Kind::ApartmentTools:
        SelectApartmentTool(product);
        break;
    default:
        break;
    }
}

// The terrain's tools, with the size their brush last had. A brush that is a user tool of its own has none.
void cTSWinProcBuildPanel::SelectTerrainProduct(cITSProduct *product)
{
    if (mKind == kWater) {
        PickTool(kWaterTool);
        SetBrushSize(mWaterBrushSize);
    } else if (mKind == Kind::TerrainPaints) {
        if (const auto paint = ProductAs<nTSCatalogProducts::cITSProductTerrainPaint>(product)) {
            PickTool(kTerrainPaintTool, paint->GetName());
            SetBrushSize(mTerrainPaintSize);
        }
    } else if (const auto brush = ProductAs<cITSProductTerrainSculptBrush>(product)) {
        PickTool(kTerrainSculptTool, brush->GetName());
        SetBrushSize(mTerrainBrushSize);
    } else if (const auto tool = ProductAs<cITSProductUserToolProxy>(product)) {
        PickTool(tool->GetUserToolClassId());
        if (PanelWindow()) ShowChild(kBrushSizeControls, false);
    }
}

void cTSWinProcBuildPanel::SelectApartmentTool(cITSProduct *product)
{
    if (const auto roof = ProductAs<cITSProductRoof>(product)) PickTool(kRoofTool, roof->GetRoofId());
    if (const auto partition = ProductAs<cITSProductPartition>(product)) PickTool(kWallTool, partition->GetGuid());
    if (const auto object = ProductAs<cITSProductObject>(product)) {
        const uint32_t guid = GuidOf(object.Get());
        if (guid != kGardenPlotGuid) {
            PickTool(kObjectTool, guid);
        } else if (IsBusinessView()) {
            PickTool(kObjectTool, 0u);
        } else {
            PickTool(kGardenPlotTool, guid);
        }
    }
}

// ---- the buttons -----------------------------------------------------------------------------------------------------

bool cTSWinProcBuildPanel::OnButton(Window *, WindowMessage *message)
{
    const auto button = static_cast<uint32_t>(message->param2);
    switch (button) {
    case kUndoButton:
        if (mUndoManager && mUndoManager->CanUndo()) mUndoManager->Undo();
        break;
    case kRedoButton:
        if (mUndoManager && mUndoManager->CanRedo()) mUndoManager->Redo();
        break;
    case kToolsPageButton: ShowPage(kToolsPage, true, false); break;
    case kCollectionsPageButton: ShowPage(kCollectionsPage, true, false); break;
    case kDayAndNightButton:
        if (Toolbar()) Toolbar()->SwitchDayAndNight();
        break;
    case kFlattenLotButton: FlattenLot(); break;
    case kSmallBrushButton: SetBrushSize(kSmallBrush); break;
    case kMediumBrushButton: SetBrushSize(kMediumBrush); break;
    case kLargeBrushButton: SetBrushSize(kLargeBrush); break;
    default: break;
    }

    // An id is in one of the tables at most.
    for (const ToolButton &each : kToolButtons)
        if (each.mButton == button) SelectTool(each.mKind);
    for (const CategoryControls &each : kCategories) {
        if (each.mMenuButton == button) ShowCategory(each.mCategory, kNoKind, {}, 0);
        if (each.mBackButton == button) ShowPage(kToolsPage, true, true);
    }
    for (const KindButton &each : kKindButtons)
        if (each.mButton == button) ShowKind(each.mKind, {}, 0);
    if (button == kRoofAngleButton) { // again, after ShowKind
        EnterRoofView();
        UpdateRoofAngle();
    }
    for (const AutoRoofButton &each : kAutoRoofButtons) {
        if (each.mButton != button || !Toolbar()) continue;
        PickTool(kAutoRoofTool, each.mShape ? FindChildIsOn(PanelWindow(), kPreserveRoofsButton) | each.mShape : 0u);
    }
    return true;
}
