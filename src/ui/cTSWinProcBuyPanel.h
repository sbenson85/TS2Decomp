#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "ui/cITSWinProcCollectionsCatalog.h"
#include "ui/cTSWinProcCatalog.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

class cITSUserToolUndoManager;
class cRZVariant;

// cITSWinProcBuyPanel (iid 0x37d98e44): no methods of its own.
class cITSWinProcBuyPanel : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x37d98e44;
};

// cTSWinProcBuyPanel (0xa0 bytes; RVAs 1.18.0.187): the panel of the buy mode. Its tabs list the objects for sale by what
// they do, by the room they are for, by the player's collections, or by the part of a community lot they are for. The first
// two and the last have a page to pick a sort from, then one to narrow it down, beside which the catalogue's grid opens.
//
// Faces: cRZWinProc4 (the game's vtable 0xde4e5c), cITSWinProcUCPSubPanel (0xde4ec4 at +8), cITSWinProcBuyPanel (0xde4f08 at
// +0x14) and cIGZMessageTarget2 (0xde4f18 at +0x18).
class cTSWinProcBuyPanel : public cTSWinProcUCPSubPanel, public cITSWinProcBuyPanel, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0xa0;
    static constexpr uint32_t kOriginalVTable = 0xde4e5c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde4ec4;
    static constexpr uint32_t kOriginalBuyPanelVTable = 0xde4f08;
    static constexpr uint32_t kOriginalTargetVTable = 0xde4f18;

    // The sorts are bits of the object definition's fields (catalog_field in ui/CatalogProducts.h).
    static constexpr int32_t kNoSort = -1;    // the page to pick one from is shown
    static constexpr int32_t kAllSubsorts = 0;
    enum FunctionSort : int32_t {
        kSeating = 1,
        kSurfaces = 2,
        kAppliances = 4,
        kElectronics = 8,
        kPlumbing = 0x10,
        kDecorative = 0x20,
        kGeneral = 0x40,
        kLighting = 0x80,
        kHobbies = 0x100,
    };
    static constexpr uint32_t kFunctionSortCount = 9;
    enum RoomSort : int32_t {
        kKitchen = 1,
        kBedroom = 2,
        kBathroom = 4,
        kLivingRoom = 8,
        kOutside = 0x10,
        kDiningRoom = 0x20,
        kMiscRoom = 0x40,
        kStudy = 0x80,
        kKidsRoom = 0x100,
    };
    enum CommunitySort : int32_t {
        kDining = 1,
        kShopping = 2,
        kOutdoor = 4,
        kStreet = 8,
        kMiscCommunity = 0x80,
    };

    enum Tab : uint32_t {
        kFunctionTab = 0xa000,
        kRoomTab = 0xc000,
        kCollectionTab = 0xe000,
        kCommunityTab = 0xf000,
    };

    // The controls outside the tabs' pages.
    enum Control : uint32_t {
        kSledgehammerButton = 0xae,
        kDesignButton = 0xcc607030,
        kPlaceButton = 0xcc607031,
        kEyedropperButton = 0xcc607032,
        kUndoButton = 0xcc607033,
        kRedoButton = 0xcc607034,
        kDayNightButton = 0xcc607035,
        kBuildCameraButton = 0xcc607036,
        kCeilingCameraButton = 0xcc6070af,

        kFunctionTabButton = 0x2c584e6c,
        kRoomTabButton = 0x4c578f23,
        kCollectionTabButton = 0x2cace0cd,
        kCommunityTabButton = 0x0d87dcf9,

        kCatalogGrid = 0x898f42cd,
        kCollectionsGrid = 0xe00,
    };

    // The user tools it selects (class ids).
    enum Tool : uint32_t {
        kPlaceTool = 0x492def1c,
        kFireplaceTool = 0x2b607fe7,
        kElevatorTool = 0xf02c1336,
        kFloorPatternTool = 0x897ccf8f,
        kWallPatternTool = 0x49876dc3,
        kDesignTool = 0xec606749,
        kEyedropperTool = 0x4c4dc78f,
        kSledgehammerTool = 0x7117f903,
        kForSaleTool = 0xf07476b1,
    };

    // The background of the panel, there twice: for the usual view and for that of a business. It starts with one of four
    // pieces, for each tab its own, goes on in a strip as wide as the page needs and ends in a cap.
    struct Background {
        cRZAutoRefCount<ifaces::cIGZWin> mCap;             // +0x00
        cRZAutoRefCount<ifaces::cIGZWin> mStrip;           // +0x04
        cRZAutoRefCount<ifaces::cIGZWin> mFunctionStart;   // +0x08
        cRZAutoRefCount<ifaces::cIGZWin> mCollectionStart; // +0x0c
        cRZAutoRefCount<ifaces::cIGZWin> mRoomStart;       // +0x10
        cRZAutoRefCount<ifaces::cIGZWin> mCommunityStart;  // +0x14
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnBuyPanelVTable();
    static const void *OwnTargetVTable();

    static cITSWinProcBuyPanel *Create(); // 0x6397ff (__cdecl): a new one, not counted

    cTSWinProcBuyPanel();                    // 0x6381cd
    ~cTSWinProcBuyPanel() noexcept override; // 0x638329 (deleting: 0x638479)
    cTSWinProcBuyPanel(const cTSWinProcBuyPanel &) = delete;
    cTSWinProcBuyPanel &operator=(const cTSWinProcBuyPanel &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x639a34
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x63cbbe: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x63d7fc: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x63d782

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel3() override; // slot 3, 0x63849b: for the lot that is loaded
    void UnidentifiedPanel4() override; // slot 4, 0x639a89: when it is shown

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x63852f

    // The commands of the window's children.
    bool OnButton(ifaces::cIGZWin *window, WindowMessage *message);          // 0x63d07d
    bool OnButtonToggled(ifaces::cIGZWin *window, WindowMessage *message);   // 0x63d6fb: the two cameras'
    bool OnProductSelected(ifaces::cIGZWin *window, WindowMessage *message); // 0x639845

    // The tools. `guid`: the object to place, 0 for none; `argument`: what another tool needs, null for none.
    void SelectTool(uint32_t toolClass, uint32_t guid, cRZVariant *argument); // 0x63a306
    void UpdateUndoButtons();                                                 // 0x639b0d

    // The tabs and their pages. `subsort` and `function`: kNoSort for the one shown last; `guid`: an object to select in the
    // catalogue, 0 for none.
    void SelectTab(uint32_t tab, bool resetTool, bool showTop);               // 0x639d6d
    void ShowFunctionSort(int32_t sort, int32_t subsort, uint32_t guid);      // 0x63ad5f
    void ShowFunctionSubsort(int32_t subsort, uint32_t guid);                 // 0x63b215
    void ShowRoomSort(int32_t room);                                          // 0x63b9ea
    void ShowRoomFunction(int32_t function);                                  // 0x63bca2
    void ShowCommunitySort(int32_t sort, int32_t function, uint32_t guid);    // 0x63a6c0
    void ShowCommunityFunction(int32_t function, uint32_t guid);              // 0x63a987
    void ShowCollections();                                                   // 0x63a4ca
    void ShowSelectedCollection();                                            // 0x63bf29

    void UpdateSortButtons();                      // 0x638a59: disables those that have nothing to show
    void UpdateSubsortButtons(int32_t sort);       // 0x63c17d
    void UpdateRoomButtons(int32_t room);          // 0x63ca62
    void UpdateCommunityButtons(int32_t sort);     // 0x63c021
    void SelectButton(uint32_t button, bool on);   // 0x63bf80
    void Layout();                                 // 0x639b6a: ends the panel where the catalogue does

    // Where the catalogue lists an object, false when it doesn't. 0x639768 / 0x6396ad
    bool FindFunctionSort(uint32_t guid, int32_t *sort, int32_t *subsort);
    bool FindCommunitySort(uint32_t guid, int32_t *sort, int32_t *function);

    cITSUserToolUndoManager *mUndoManager = nullptr;                 // +0x1c: not counted
    MessageIdSet mMessageIds;                                        // +0x20
    Background mHome;                                                // +0x28
    cRZAutoRefCount<cITSWinProcCatalog> mCatalog;                    // +0x40
    cRZAutoRefCount<cITSWinProcCollectionsCatalog> mCollections;     // +0x44
    Background mBusiness;                                            // +0x48
    int32_t mFunctionSort = kNoSort;                                 // +0x60
    int32_t mRoomSort = kNoSort;                                     // +0x64
    int32_t mRoomFunction = kNoSort;                                 // +0x68: a FunctionSort
    int32_t mCommunitySort = kNoSort;                                // +0x6c
    int32_t mCommunityFunction = kNoSort;                            // +0x70: a FunctionSort
    int32_t mFunctionSubsorts[kFunctionSortCount] = {1, 1, 1, 1, 1, 1, 1, 1, 1}; // +0x74: the last one of each sort
    uint32_t mTab = kFunctionTab;                                    // +0x98
    // +0x9c: the tool places objects and has none yet. DEVIATION(init): 0x6381cd leaves it unset; slot 4 clears it.
    bool mIsToolIdle = false;
    bool mIsCommunityLot = false; // +0x9d: or a hotel

private:
    ifaces::cIGZWin *PanelWindow() { return static_cast<ifaces::cIGZWin *>(GetSecond()); }
    void ShowChild(uint32_t child, bool shown);
    void EnableChild(uint32_t child, bool enabled);
    void PressChild(uint32_t child, bool pressed);

    void OnToolChosen(uint32_t toolClass, uint32_t guid, cIGZUnknown *subject);
    void SwitchToBuyMode();
    void TellMaterials(cITSObject *object);
    void ShowPageBeside(ifaces::cIGZWin *frame, ifaces::cIGZWin *page, ifaces::cIGZWin *homeStart,
                        ifaces::cIGZWin *businessStart);
    void MoveCatalog(int32_t left);
    bool ShowPageOfButton(uint32_t button);
    bool SelectObject(uint32_t guid);
    void FinishPage(bool isObjectSelected);
};
static_assert(sizeof(cTSWinProcBuyPanel) == cTSWinProcBuyPanel::kSize, "size");
static_assert(offsetof(cTSWinProcBuyPanel, mUndoManager) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcBuyPanel, mMessageIds) == 0x20, "layout");
static_assert(offsetof(cTSWinProcBuyPanel, mHome) == 0x28, "layout");
static_assert(offsetof(cTSWinProcBuyPanel, mCatalog) == 0x40, "layout");
static_assert(offsetof(cTSWinProcBuyPanel, mCollections) == 0x44, "layout");
static_assert(offsetof(cTSWinProcBuyPanel, mBusiness) == 0x48, "layout");
static_assert(offsetof(cTSWinProcBuyPanel, mFunctionSort) == 0x60, "layout");
static_assert(offsetof(cTSWinProcBuyPanel, mFunctionSubsorts) == 0x74, "layout");
static_assert(offsetof(cTSWinProcBuyPanel, mTab) == 0x98, "layout");
static_assert(offsetof(cTSWinProcBuyPanel, mIsToolIdle) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcBuyPanel, mIsCommunityLot) == 0x9d, "layout");

extern "C" const uint8_t cTSWinProcBuyPanel_Constructor; // 0x6381cd
extern "C" const uint8_t cTSWinProcBuyPanel_Destructor;  // 0x638329

extern "C" const OwnedVTable ts2_cTSWinProcBuyPanel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBuyPanel_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBuyPanel_buypanel_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBuyPanel_target_vftable;
inline const void *cTSWinProcBuyPanel::OwnVTable() { return &ts2_cTSWinProcBuyPanel_vftable; }
inline const void *cTSWinProcBuyPanel::OwnFaceVTable() { return &ts2_cTSWinProcBuyPanel_face_vftable; }
inline const void *cTSWinProcBuyPanel::OwnBuyPanelVTable() { return &ts2_cTSWinProcBuyPanel_buypanel_vftable; }
inline const void *cTSWinProcBuyPanel::OwnTargetVTable() { return &ts2_cTSWinProcBuyPanel_target_vftable; }

// The game's slot RVAs (src/hook/tables/cTSWinProcBuyPanel.cpp).
struct cTSWinProcBuyPanelAdapters {
    using Self = cTSWinProcBuyPanel;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall UnidentifiedPanel3(cITSWinProcUCPSubPanel *face);
    static void __fastcall UnidentifiedPanel4(cITSWinProcUCPSubPanel *face);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
