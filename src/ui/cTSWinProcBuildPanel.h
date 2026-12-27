#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cITSWinProcCollectionsCatalog.h"
#include "ui/cTSWinProcCatalog.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

class cIGZMessage2Standard;
class cITSObject;
class cITSProduct;
class cITSProductObject;
class cITSUserToolUndoManager;

// cITSWinProcBuildPanel (iid 0x17d98e40, 3 slots): says a sub-panel is the build panel; nothing of its own.
class cITSWinProcBuildPanel : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x17d98e40;
};

// cTSWinProcBuildPanel (0xb0 bytes; RVAs 1.18.0.187): the build mode's panel. It has two pages: the build tools, as a menu of
// categories that each lead to the kinds of product in them, and the player's collections. Beside either is the catalogue's
// grid with the products of the kind or the collection. Picking a product, or one of the tools without products, gives the
// main toolbar the user tool that places it.
//
// Faces: cRZWinProc4 (the game's vtable 0xde4d5c), cITSWinProcUCPSubPanel (0xde4dc4 at +8), cITSWinProcBuildPanel (0xde4e08
// at +0x14) and cIGZMessageTarget2 (0xde4e18 at +0x18).
class cTSWinProcBuildPanel : public cTSWinProcUCPSubPanel, public cITSWinProcBuildPanel, public cIGZMessageTarget2 {
public:
    using Window = ifaces::cIGZWin;
    using Kind = CatalogKind;

    // What a product that isn't an object is asked for by: the name of its pattern or an id. None is 0.
    union ProductKey {
        void *mData = nullptr; // as a message carries it
        const char *mName;
        uint32_t mId;
    };

    static constexpr uint32_t kSize = 0xb0;
    static constexpr uint32_t kOriginalVTable = 0xde4d5c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde4dc4;
    static constexpr uint32_t kOriginalBuildVTable = 0xde4e08;
    static constexpr uint32_t kOriginalTargetVTable = 0xde4e18;

    // The pages, by the window of their first menu.
    enum Page : int32_t { kToolsPage = 0xa000, kCollectionsPage = 0xa09 };

    // The categories of the tools' menu. (There is none with the number 0xc.)
    enum Category : int32_t {
        kNoCategory = -1, // the menu itself
        kWalls = 1,
        kDecksAndFoundations = 2,
        kDoorsAndWindows = 3,
        kFloors = 4,
        kWallCoverings = 5,
        kStairs = 6,
        kTerrain = 7,
        kGarden = 8,
        kRoofs = 9,
        kMiscellaneous = 0xa,
        kDriveways = 0xb,
        kArchitecture = 0xd,
    };

    // The kinds the catalogue has no products for: each is a user tool of its own.
    static constexpr Kind kNoKind{0xffffffff};
    static constexpr Kind kSelectObject{7};
    static constexpr Kind kWater = Kind::Water;                   // its tool is cTSUserToolWater
    static constexpr Kind kStairsRailing{0xf};
    static constexpr Kind kEyedropper{0x2d};
    static constexpr Kind kObjectDesign{0x2f};
    static constexpr Kind kAutoRoof{0x30};
    static constexpr Kind kObjectForSale{0x38};
    static constexpr Kind kSledgehammer{0x39};
    static constexpr Kind kFlattenLot{0x3a};
    static constexpr Kind kRoofAngle{0x3e};

    // The sizes of the terrain tools' brush.
    enum BrushSize : int32_t { kSmallBrush = 0, kMediumBrush = 1, kLargeBrush = 2 };

    // The user tools it hands to the main toolbar, by their class ids.
    enum UserTool : uint32_t {
        kObjectTool = 0x492def1c,
        kWallTool = 0xa9e3b32b,
        kWallpaperTool = 0x49876dc3,
        kFloorPatternTool = 0x897ccf8f,
        kFireplaceTool = 0x2b607fe7,
        kGardenPlotTool = 0xb2377532,
        kModularStairsTool = 0xcb33f9eb,
        kStairsRailingTool = 0x2c7bf690,
        kElevatorTool = 0xf02c1336,
        kAwningTool = 0xf03ab5b6,
        kDeckFoundationTool = 0xeaccdf17,
        kCurvedPoolTool = 0x716b1084,
        kRoofTool = 0x8b79eee4,
        kAutoRoofTool = 0x8d3de5db,
        kRoofPatternTool = 0x6bd78eb3,
        kRoofAngleTool = 0x95bfcd91,
        kTerrainSculptTool = 0x2b96e8ed,
        kTerrainPaintTool = 0x4b85c71b,
        kWaterTool = 0x8b71a04c,
        kFlattenLotTool = 0x5112d6a0,
        kEyedropperTool = 0x4c4dc78f,
        kSledgehammerTool = 0x7117f903,
        kObjectDesignTool = 0xec606749,
        kObjectForSaleTool = 0xf07476b1,
    };

    // The children. The menu, the categories and the kinds have theirs in the tables of cTSWinProcBuildPanelModes.size.cpp.
    enum Control : uint32_t {
        kUndoButton = 0xa1,
        kRedoButton = 0xa2,
        kTopDownViewButton = 0xa3,
        kEyedropperButton = 0xa4,
        kSelectObjectButton = 0xa5,
        kToolsPageButton = 0xa6,
        kCollectionsPageButton = 0xa7,
        kToolsWindow = 0xa8,       // the menu, and the categories' windows
        kCollectionsWindow = 0xa9, // the grid of the collections
        kDayAndNightButton = 0xaa,
        kObjectDesignButton = 0xab,
        kAutoRoofControls = 0xac,
        kRoofAngleControls = 0xad,
        kFlattenLotButton = 0xad, // the same number as the controls'
        kSledgehammerButton = 0xae,
        kCeilingViewButton = 0xaf,

        kToolsStart = 0xb1, // the backdrop, see mMiddle
        kPlainStart = 0xb2,
        kCollectionsStart = 0xb3,
        kMiddle = 0xb4,
        kEnd = 0xb5,
        kBusinessToolsStart = 0xf1,
        kBusinessPlainStart = 0xf2,
        kBusinessCollectionsStart = 0xf3,
        kBusinessMiddle = 0xf4,
        kBusinessEnd = 0xf5,

        kMenuWindow = 0xa000, // in the tools' window
        kCatalogWindow = 0xad502bbf,

        kStairsRailingButton = 0xb620,
        kBrushSizeControls = 0xb750,
        kSmallBrushButton = 0xb751,
        kMediumBrushButton = 0xb752,
        kLargeBrushButton = 0xb753,
        kRoofAngleButton = 0xb960,

        // "Preserve Existing Roofs": the low bit of what 0x63726f gives the tool.
        kPreserveRoofsButton = 0xc400,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnBuildVTable();
    static const void *OwnTargetVTable();

    static cITSWinProcBuildPanel *Create(); // 0x6333a1 (__cdecl): a new one, not counted

    cTSWinProcBuildPanel();                    // 0x63243d
    ~cTSWinProcBuildPanel() noexcept override; // 0x6325cb (deleting: 0x632741)
    cTSWinProcBuildPanel(const cTSWinProcBuildPanel &) = delete;
    cTSWinProcBuildPanel &operator=(const cTSWinProcBuildPanel &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x63346c
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(Window *window, WindowMessage *message) override; // slot 3, 0x632cc3: the roof angle's controls
    bool OnGenMessage5(Window *window, WindowMessage *message) override;    // slot 6, 0x636da8: attached
    bool OnGenMessage6(Window *window, WindowMessage *message) override;    // slot 7, 0x637f4a: detached
    bool OnCommand(Window *window, WindowMessage *message) override;        // slot 13, 0x637ee7

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel3() override; // slot 3, 0x63276b: the grids are told what kind of lot it is
    void UnidentifiedPanel4() override; // slot 4, 0x6334d0: when it is shown

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x6327e5

    // ---- what it shows ----
    // 0x633b0d: `selectTool`: the tool that selects objects is taken up; `showMenu`: the tools' menu, not the last category.
    void ShowPage(int32_t page, bool selectTool, bool showMenu);
    // 0x634fc3: with the products of `kind`, or for kNoKind of the kind that was last shown in the category. `key` and `guid`
    // are ShowKind's.
    void ShowCategory(int32_t category, Kind kind, ProductKey key, uint32_t guid);
    // 0x6357af: selects one of the products: the pattern of the name or the partition or awning of the id `key`; without a
    // key the one that is or makes the object `guid`; without either, or when it isn't there, the first.
    void ShowKind(Kind kind, ProductKey key, uint32_t guid);
    void ShowCollections();      // 0x634db7
    void OnCollectionSelected(); // 0x636d61
    void UpdateLayout();         // 0x6335ae: fits the backdrop and the panel to what is shown
    void UpdateUndoButtons();    // 0x63354a
    void MakeRoofAngleControls(); // 0x636ac0
    void UpdateRoofAngle();      // 0x6380a6: the slider's angle into its text and the tool

    // ---- the tools ----
    void SelectTool(Kind kind);                      // 0x634c1f: one without products; nothing but in build mode
    void SelectProduct(cITSProduct *product);        // 0x634291: the tool that places it
    void SelectApartmentTool(cITSProduct *product);  // 0x6337e5
    void SetBrushSize(int32_t size);                 // 0x6339bc
    void EnterRoofView();                            // 0x633448
    void LeaveRoofView();                            // 0x63341c

    // 0x632f64: where the panel has what a user tool places: an object by `guid` (which is set to 0 when `key` says it), the
    // rest by `key`. False when it has it nowhere, or not in the business view.
    bool FindProductKind(uint32_t tool, uint32_t *guid, ProductKey *key, int32_t *category, Kind *kind);
    static bool IsHiddenInBusinessView(Kind kind); // 0x6333f3 (__cdecl)

    static uint32_t SliderTrackImage(); // 0x6333e7
    static uint32_t SliderThumbImage(); // 0x6333ed

    // ---- commands ----
    bool OnButton(Window *window, WindowMessage *message);          // 0x63726f
    bool OnButtonToggled(Window *window, WindowMessage *message);   // 0x637e4b
    bool OnProductSelected(Window *window, WindowMessage *message); // 0x637ed0

    // +0x1c: the main toolbar's, not counted.
    // DEVIATION(init): 0x63243d leaves it and mKind unset; both are set before anything reads them.
    cITSUserToolUndoManager *mUndoManager = nullptr;
    MessageIdSet mMessageIds; // +0x20

    // The backdrop is a start, a middle that is stretched and an end. The start depends on what is shown: the menu and most
    // categories, a category without kinds, or the collections. The business view has a backdrop of its own.
    cRZAutoRefCount<Window> mMiddle;                   // +0x28
    cRZAutoRefCount<Window> mEnd;                      // +0x2c
    cRZAutoRefCount<Window> mToolsStart;               // +0x30
    cRZAutoRefCount<Window> mPlainStart;               // +0x34
    cRZAutoRefCount<Window> mCollectionsStart;         // +0x38
    cRZAutoRefCount<cITSWinProcCatalog> mCatalog;      // +0x3c
    cRZAutoRefCount<cITSWinProcCollectionsCatalog> mCollections; // +0x40
    cRZAutoRefCount<cIGZWinBtn> mUndoButton;           // +0x44
    cRZAutoRefCount<cIGZWinBtn> mRedoButton;           // +0x48
    cRZAutoRefCount<Window> mBusinessEnd;              // +0x4c
    cRZAutoRefCount<Window> mBusinessMiddle;           // +0x50
    cRZAutoRefCount<Window> mBusinessToolsStart;       // +0x54
    cRZAutoRefCount<Window> mBusinessPlainStart;       // +0x58
    cRZAutoRefCount<Window> mBusinessCollectionsStart; // +0x5c
    cRZAutoRefCount<cIGZWinScrollbar2> mAngleSlider;   // +0x60
    cRZAutoRefCount<cIGZWinTextEdit> mAngleEdit;       // +0x64

    // What is shown, and what was last shown in each category that has a choice. The control panel's state keeps these for
    // the next build panel.
    int32_t mPage = kToolsPage;                      // +0x68
    int32_t mCategory = kNoCategory;                 // +0x6c
    Kind mKind = Kind::Walls;                        // +0x70
    Kind mWallKind = Kind::Walls;                    // +0x74
    Kind mTerrainKind = Kind::TerrainBrushes;        // +0x78
    Kind mGardenKind = Kind::Trees;                  // +0x7c
    Kind mDoorKind = Kind::Doors;                    // +0x80
    Kind mWallCoveringKind = Kind::BrickWalls;       // +0x84
    Kind mFloorKind = Kind::StoneFloors;             // +0x88
    Kind mRoofKind = kAutoRoof;                      // +0x8c
    Kind mMiscellaneousKind = Kind::Columns;         // +0x90
    Kind mStairsKind = Kind::StairObjects;           // +0x94
    int32_t mTerrainBrushSize = kSmallBrush;         // +0x98
    int32_t mTerrainPaintSize = kSmallBrush;         // +0x9c
    int32_t mWaterBrushSize = kSmallBrush;           // +0xa0
    // Unused: 0x63243d writes 0x3e (kRoofAngle), and none of the class's 37 functions reads it.
    Kind mUnidentifiedA4 = kRoofAngle;
    bool mIsForCommunityLot = false; // +0xa8: a hotel counts as one
    int32_t mViewBeforeRoof = -1;    // +0xac: the main toolbar's view, once the roof angle's tool was used

private:
    Window *PanelWindow() { return static_cast<Window *>(GetSecond()); }
    void ShowChild(uint32_t id, bool shown);
    void EnableChild(uint32_t id, bool enabled);
    void PressButton(uint32_t id, bool pressed);
    void SelectButton(uint32_t id, bool selected);

    struct Restrictions;
    void ShowCatalogStart(bool isPlain);
    static void PlaceEnd(Window *end, Window *middle);
    void EnableMenuButtons(const Restrictions &restrictions, bool isBusinessView);
    void LayOutCategory(Window *tools);
    void EnableMiscellaneousButtons(bool isBusinessView);
    void ShowProducts(Kind kind, ProductKey key, uint32_t guid);
    void ShowRoofControls(Kind kind);
    int32_t FindProduct(Kind kind, ProductKey key, uint32_t guid);
    Kind LastKind() const;

    void SelectCollectedProduct(cITSProduct *product);
    void SelectProductOfKind(cITSProduct *product);
    void SelectTerrainProduct(cITSProduct *product);
    void FlattenLot();
    void ShowRoofAngleText();
    void KeepDigits();
    void OnToolWanted(cIGZMessage2Standard *message);
    void OnButtonKey(uint32_t message);
    static void SendMaterialsShown(cITSObject *object);
    static uint32_t GuidOf(cITSProductObject *object);
    template <class Visit> void ForEachRemembered(Visit visit);
};
static_assert(sizeof(cTSWinProcBuildPanel) == cTSWinProcBuildPanel::kSize, "size");
static_assert(offsetof(cTSWinProcBuildPanel, mUndoManager) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mMessageIds) == 0x20, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mMiddle) == 0x28, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mCatalog) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mBusinessEnd) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mAngleSlider) == 0x60, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mPage) == 0x68, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mKind) == 0x70, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mStairsKind) == 0x94, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mTerrainBrushSize) == 0x98, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mUnidentifiedA4) == 0xa4, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mIsForCommunityLot) == 0xa8, "layout");
static_assert(offsetof(cTSWinProcBuildPanel, mViewBeforeRoof) == 0xac, "layout");

extern "C" const uint8_t cTSWinProcBuildPanel_Constructor; // 0x63243d
extern "C" const uint8_t cTSWinProcBuildPanel_Destructor;  // 0x6325cb

extern "C" const OwnedVTable ts2_cTSWinProcBuildPanel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBuildPanel_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBuildPanel_build_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBuildPanel_target_vftable;
inline const void *cTSWinProcBuildPanel::OwnVTable() { return &ts2_cTSWinProcBuildPanel_vftable; }
inline const void *cTSWinProcBuildPanel::OwnFaceVTable() { return &ts2_cTSWinProcBuildPanel_face_vftable; }
inline const void *cTSWinProcBuildPanel::OwnBuildVTable() { return &ts2_cTSWinProcBuildPanel_build_vftable; }
inline const void *cTSWinProcBuildPanel::OwnTargetVTable() { return &ts2_cTSWinProcBuildPanel_target_vftable; }

// The game's slot RVAs (src/hook/tables/cTSWinProcBuildPanel.cpp).
struct cTSWinProcBuildPanelAdapters {
    using Self = cTSWinProcBuildPanel;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall UnidentifiedPanel3(cITSWinProcUCPSubPanel *face);
    static void __fastcall UnidentifiedPanel4(cITSWinProcUCPSubPanel *face);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
