#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "ts/cITSProduct.h"
#include "ts/cTSInventory.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSCatalog;
enum class NeighborhoodObjectKind : uint32_t;

// The groups of products the build mode's panel shows (cITSWinProcCatalog::ShowKind). A number between these shows nothing.
enum class CatalogKind : uint32_t {
    Walls = 0,
    WallPatterns = 1,
    Fireplaces = 2,
    FloorPatterns = 3,
    Doors = 4,
    Roofs = 6,
    DecksAndFoundations = 8,
    TerrainPaints = 9,
    Water = 0xa,                   // water: cTSUserToolWater
    TerrainBrushes = 0xb,
    MansardToDiagonalRoofs = 0xc,
    RoofPatterns = 0xd,
    StairObjects = 0xe,
    ModularStairs = 0x10,
    FencesAndArches = 0x11,
    Columns = 0x12,
    TallWindows = 0x13,
    Windows = 0x14,
    Gates = 0x15,
    Archways = 0x16,
    DoorsAndWindows = 0x17,
    Trees = 0x18,
    Shrubs = 0x19,
    Flowers = 0x1a,
    Garden = 0x1b,
    BrickWalls = 0x1c, // the wall patterns by what they are made of
    MasonryWalls = 0x1d,
    SidingWalls = 0x1e,
    PouredWalls = 0x1f,
    PaintWalls = 0x20,
    WallpaperWalls = 0x21,
    TileWalls = 0x22,
    PanelingWalls = 0x23,
    OtherWalls = 0x24,
    StoneFloors = 0x25, // the floor patterns
    BrickFloors = 0x26,
    WoodFloors = 0x27,
    CarpetFloors = 0x28,
    LinoleumFloors = 0x29,
    TileFloors = 0x2a,
    PouredFloors = 0x2b,
    OtherFloors = 0x2c,
    Pools = 0x2e,
    TallColumns = 0x31,
    ArchObjects = 0x32,
    TallDoors = 0x33,
    HalfWalls = 0x34,
    Driveways = 0x35,
    Elevators = 0x36,
    Awnings = 0x37,
    ApartmentTools = 0x3c,
    ArchitecturalObjects = 0x3d,
    NeighborhoodFlora = 0x42, // the decorations by nTSCatalogProducts::NeighborhoodObjectKind
    NeighborhoodStone = 0x43,
    NeighborhoodLandmarks = 0x44,
    NeighborhoodEffects = 0x45,
    NeighborhoodMisc = 0x46,
};

// cITSWinProcCatalog (iid 0x8bd6135c, 24 slots): the grid of the catalogue's products. The sorts and subsorts are bits of the
// object definition's fields (catalog_field in ui/CatalogProducts.h); a subsort of 0 takes them all.
class cITSWinProcCatalog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x8bd6135c;

    virtual void ShowKind(CatalogKind kind) = 0;                            // slot 3, 0x75100e
    virtual void ShowFunctionSort(uint32_t sort, uint32_t subsort) = 0;     // slot 4, 0x750c47
    virtual void ShowBuildSort(uint32_t sort, uint32_t subsort) = 0;        // slot 5, 0x75042b
    virtual void ShowRoomSort(uint32_t room, uint32_t function) = 0;        // slot 6, 0x750d94
    virtual void ShowCommunitySort(uint32_t sort, uint32_t function) = 0;   // slot 7, 0x750b58
    virtual void ShowCollection(cIGZUnknown *collection) = 0;               // slot 8, 0x750e83
    // Whether there is anything to show.
    virtual bool HasFunctionSort(uint32_t sort, uint32_t subsort) = 0;      // slot 9, 0x74fc47
    virtual bool HasRoomSort(uint32_t room, uint32_t function) = 0;         // slot 10, 0x74fd51
    virtual bool HasCommunitySort(uint32_t sort, uint32_t function) = 0;    // slot 11, 0x74fba9
    virtual bool HasBuildSort(uint32_t sort, uint32_t subsort) = 0;         // slot 12, 0x74fb25
    virtual bool HasKind(CatalogKind kind) = 0; // slot 13, 0x74fdef: false for all but the kinds of wall pattern
    virtual void Show() = 0;                                                // slot 14, folded 0x5db0a4
    virtual void Hide() = 0;                                                // slot 15, 0x7502ba
    virtual bool IsVisible() = 0;                                           // slot 16, folded 0x661f79
    virtual ifaces::cIGZWin *GetWindow() = 0;                               // slot 17, folded 0x5da154
    virtual cITSProduct *GetProductAt(uint32_t index) = 0;                  // slot 18, 0x752031: null past the end
    virtual uint32_t GetProductCount() = 0;                                 // slot 19, 0x751740
    virtual void Clear() = 0;                                               // slot 20, 0x74ff0b
    virtual void SelectProduct(cITSProduct *product) = 0;                   // slot 21, 0x75211d: nothing if it isn't shown
    // slot 22, folded 0x1489f0: only products a community lot has a use for count as available, and are listed.
    virtual void SetIsForCommunityLot(bool isForCommunityLot) = 0;
    virtual void SetExpandable(bool expandable) = 0;                        // slot 23, 0x7520ef
};

// cTSWinProcCatalog (0x19c bytes; RVAs 1.18.0.187): the grid of products in the panels of the build and buy modes and of the
// neighbourhood's decorations. It can show a sort of the catalogue or one of the player's collections, and removes
// products from a collection or, for custom content, from the game.
//   +0x000 cTSWinProcGrid (the game's vtables 0xdf7438, 46 slots; +0x08 0xdf74f4; +0x0c 0xdf7508)
//   +0x160 cITSWinProcCatalog (0xdf751c, 24 slots)
//   +0x164 cIGZMessageTarget2 (0xdf7580, 4 slots)
//
// A real class. Its constructor is hooked for the panels that make one, so nothing reaches the game's own tables.
class cTSWinProcCatalog : public cTSWinProcGrid, public cITSWinProcCatalog, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x19c;
    static constexpr uint32_t kOriginalVTable = 0xdf7438;
    static constexpr uint32_t kOriginalGridVTable = 0xdf74f4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf7508;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf751c;
    static constexpr uint32_t kOriginalMsgTarget2VTable = 0xdf7580;

    // The buttons around the grid.
    enum Control : uint32_t {
        kRemoveFromCollectionButton = 0xa,
        kSortCollectionButton = 0x3001,
        kRemoveCustomContentButton = 0x8003,
    };

    // What it is told.
    static constexpr uint32_t kMsgFundsChanged = 0x5ab4fe71; // the old message server's
    static constexpr uint32_t kMsgLotLoaded = 0xb3;          // data 1 the lot
    static constexpr uint32_t kMsgTurnPage = 0x8ca29b6b;     // data 1: -1 for the page before, else the next
    static constexpr uint32_t kMsgAllowCustomContent = 0x0e010cbe; // the setting changed; data 2 its value

    // The commands for the window that the grid's window has as its user data.
    static constexpr int32_t kCommandProductSelected = 0x0977cae0;                     // param2 the product
    static constexpr int32_t kCommandCollectionChanged = static_cast<int32_t>(0xed634ed1); // param2 the selected product
    static constexpr int32_t kCommandSizeChanged = static_cast<int32_t>(0x8c73179e);

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTarget2VTable();

    cTSWinProcCatalog();                    // 0x74f829
    ~cTSWinProcCatalog() noexcept override; // 0x74f936 (deleting: 0x74f9fb)
    cTSWinProcCatalog(const cTSWinProcCatalog &) = delete;
    cTSWinProcCatalog &operator=(const cTSWinProcCatalog &) = delete;

    // cIGZUnknown (all five faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x75204e
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;   // slot 6, 0x7526d5: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;   // slot 7, 0x752890: detached
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mProducts.size()); } // slot 25, folded 0x5da144
    bool PopulateCell(GridCell *cell, uint32_t index) override;                     // slot 27, 0x7521ed
    bool CreateCell(ifaces::cIGZWin *window, GridCell *cell) override;              // slot 28, 0x74ff2c
    void SetCellIndex(GridCell *cell, uint32_t index) override;                     // slot 30, 0x752161
    void HideCell(GridCell *cell) override;                                         // slot 35, 0x7502f3
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override;  // slot 39, 0x752852
    bool OnItemSelected(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 40, 0x752a37
    void OnSizeChanged() override;                                                  // slot 41, 0x752966
    uint32_t GetScrollbarTrackImageId() override;                                   // slot 42, 0x7502ae
    uint32_t GetScrollbarThumbImageId() override;                                   // slot 43, 0x7502b4

    // cIGZMessageTarget
    bool DoMessage(cGZMessage *message) override; // 0x75002e

    // cITSWinProcCatalog
    void ShowKind(CatalogKind kind) override;
    void ShowFunctionSort(uint32_t sort, uint32_t subsort) override;
    void ShowBuildSort(uint32_t sort, uint32_t subsort) override;
    void ShowRoomSort(uint32_t room, uint32_t function) override;
    void ShowCommunitySort(uint32_t sort, uint32_t function) override;
    void ShowCollection(cIGZUnknown *collection) override;
    bool HasFunctionSort(uint32_t sort, uint32_t subsort) override;
    bool HasRoomSort(uint32_t room, uint32_t function) override;
    bool HasCommunitySort(uint32_t sort, uint32_t function) override;
    bool HasBuildSort(uint32_t sort, uint32_t subsort) override;
    bool HasKind(CatalogKind kind) override;
    void Show() override;
    void Hide() override;
    bool IsVisible() override;
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }
    cITSProduct *GetProductAt(uint32_t index) override;
    uint32_t GetProductCount() override { return static_cast<uint32_t>(mProducts.size()); }
    void Clear() override;
    void SelectProduct(cITSProduct *product) override;
    void SetIsForCommunityLot(bool isForCommunityLot) override { mIsForCommunityLot = isForCommunityLot; }
    void SetExpandable(bool expandable) override;

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // 0x7500e5

    bool mIsForCommunityLot = false;                              // +0x168
    bool mIsFilling = false;                                      // +0x169: ShowKind is at work; what it calls adds products
    bool mAllowsCustomContent = true;                             // +0x16a: the setting "allowCustomContent"
    std::vector<cRZAutoRefCount<cITSProduct>> mProducts;          // +0x16c
    nRZSTD::cNotificationHelp1 mNotificationHelp;                 // +0x178: the old message server's
    MessageIdSet mMessageIds;                                     // +0x184
    cRZAutoRefCount<cITSWinProcProductDescriptionPopup> mDescription; // +0x18c: made when first needed
    cRZAutoRefCount<cITSInventory> mLotInventory;                 // +0x190
    cRZAutoRefCount<cITSInventory> mNeighborhoodInventory;        // +0x194
    cRZAutoRefCount<cIGZUnknown> mCollection;                     // +0x198: the one shown, null for a sort

private:
    // The grid.
    void Refresh();                                                // 0x751f6c: after the products changed
    void UpdateButtons();                                          // 0x7524c4
    cITSProduct *GetSelectedProduct();                             // 0x750204
    void Select(uint32_t index, bool notify, bool showDescription);      // 0x7520c6
    void OnSelected(uint32_t index, bool notify, bool showDescription);  // 0x751ee8
    void TellOwner(int32_t command);
    void ShowDescription(uint32_t index);                          // 0x7522c6
    void HideDescription();                                        // 0x7502dc
    bool RemoveFromCollection();                                   // 0x751c3b
    bool SortCollection();                                         // 0x751e43
    bool RemoveCustomContent();                                    // 0x7517eb

    // What to show (cTSWinProcCatalogFill.size.cpp).
    void AddProduct(cITSProduct *product);                         // 0x74fa1d: if it is to be seen in the catalogue
    void AddUserTool(uint32_t toolClass);                          // 0x74fae7
    // Adds the products of one kind that `takes` takes; the catalogue has a pair of getters for each kind.
    template <class Product, class Filter>
    void AddProducts(uint32_t (cITSCatalog::*count)(), void *(cITSCatalog::*at)(uint32_t), Filter takes);
    template <class Product>
    void AddProducts(uint32_t (cITSCatalog::*count)(), void *(cITSCatalog::*at)(uint32_t));
    // Adds the objects whose definition `takes` takes.
    template <class Filter> void AddObjects(Filter takes);
    void AddPatterns(uint32_t type, const char *subsort);
    void ShowWalls();                                              // 0x751633
    void ShowHalfWalls();                                          // 0x750a9a
    void ShowFences();                                             // 0x750751
    void ShowFenceArches();                                        // 0x7506ef
    void ShowDecksAndFoundations();                                // 0x75058e
    void ShowPools();                                              // 0x750f2c
    void ShowModularStairs();                                      // 0x750af6
    void ShowFireplaces();                                         // 0x7507bc
    void ShowAwnings();                                            // 0x750359
    void ShowBasicRoofs();                                         // 0x751408
    void ShowMansardToDiagonalRoofs();                             // 0x750670
    void ShowRoofPatterns();                                       // 0x7513a6
    void ShowTerrainPaints();                                      // 0x751492
    void ShowTerrainBrushes();                                     // 0x7514f4
    void ShowWallPatterns(const char *subsort);                    // 0x751556
    void ShowFloorPatterns(const char *subsort);                   // 0x75081e
    void ShowNeighborhoodObjects(NeighborhoodObjectKind kind);     // 0x750511
    void ShowApartmentTools();                                     // 0x7508fb
    bool IsUnlocked(ifaces::cITSObjectDefinition *definition);     // 0x75174a
    bool IsOffered(ifaces::cITSObjectDefinition *definition);      // 0x7525e6
    bool IsInFunctionSort(ifaces::cITSObjectDefinition *definition, uint32_t sort, uint32_t subsort, bool isBusiness);
};
static_assert(sizeof(cTSWinProcCatalog) == cTSWinProcCatalog::kSize, "size");
static_assert(offsetof(cTSWinProcCatalog, mIsForCommunityLot) == 0x168, "layout");
static_assert(offsetof(cTSWinProcCatalog, mIsFilling) == 0x169, "layout");
static_assert(offsetof(cTSWinProcCatalog, mAllowsCustomContent) == 0x16a, "layout");
static_assert(offsetof(cTSWinProcCatalog, mProducts) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcCatalog, mNotificationHelp) == 0x178, "layout");
static_assert(offsetof(cTSWinProcCatalog, mMessageIds) == 0x184, "layout");
static_assert(offsetof(cTSWinProcCatalog, mDescription) == 0x18c, "layout");
static_assert(offsetof(cTSWinProcCatalog, mLotInventory) == 0x190, "layout");
static_assert(offsetof(cTSWinProcCatalog, mNeighborhoodInventory) == 0x194, "layout");
static_assert(offsetof(cTSWinProcCatalog, mCollection) == 0x198, "layout");

extern "C" const uint8_t cTSWinProcCatalog_Constructor; // 0x74f829
extern "C" const OwnedVTable ts2_cTSWinProcCatalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCatalog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCatalog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCatalog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCatalog_msgtarget2_vftable;
inline const void *cTSWinProcCatalog::OwnVTable() { return &ts2_cTSWinProcCatalog_vftable; }
inline const void *cTSWinProcCatalog::OwnGridVTable() { return &ts2_cTSWinProcCatalog_grid_vftable; }
inline const void *cTSWinProcCatalog::OwnMsgTargetVTable() { return &ts2_cTSWinProcCatalog_msgtarget_vftable; }
inline const void *cTSWinProcCatalog::OwnFaceVTable() { return &ts2_cTSWinProcCatalog_face_vftable; }
inline const void *cTSWinProcCatalog::OwnMsgTarget2VTable() { return &ts2_cTSWinProcCatalog_msgtarget2_vftable; }
