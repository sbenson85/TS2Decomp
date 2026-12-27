#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "ui/cITSWinProcRewardsCatalog.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
class cIGZWin;
class cITSMainToolbar;
class cITSObject;
class cITSUserToolUndoManager;
class cTSWinProcAddToInventoryPanel;

// cTSWinProcPanelRewards (0x50 bytes; RVAs 1.18.0.187): the live mode panel's rewards and inventory. It shows one of four
// grids for the selected Sim: the career rewards, the aspiration rewards, what they carry, and the shopping cart.
//
// Faces: cRZWinProc4 (the game's vtable 0xde6a1c), cITSWinProcUCPSubPanel (0xde6a88 at +8), cITSWinProcPanelRewards
// (0xde6acc at +0x14) and cIGZMessageTarget2 (0xde6aec at +0x18).
class cTSWinProcPanelRewards : public cTSWinProcUCPSubPanel, public cITSWinProcPanelRewards, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x50;
    static constexpr uint32_t kOriginalVTable = 0xde6a1c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde6a88;
    static constexpr uint32_t kOriginalRewardsVTable = 0xde6acc;
    static constexpr uint32_t kOriginalTargetVTable = 0xde6aec;

    // Which grid is shown.
    enum Mode : uint32_t {
        kCareerRewards = 1,
        kAspirationRewards = 2,
        kInventory = 3,
        kShoppingCart = 4,
    };

    // The children. Each mode has two sets of controls, and slot 10 says which; the inventories' have another two for when
    // the grid is expanded.
    enum Control : uint32_t {
        kCareerControlsA = 0x10000000,
        kCareerControlsB = 0x20000000,
        kAspirationControlsA = 0x30000000,
        kAspirationControlsB = 0x40000000,
        kInventoryControlsA = 0x11000000,
        kInventoryControlsB = 0x12000000,
        kInventoryExpandedA = 0x17000000,
        kInventoryExpandedB = 0x18000000,
        kCartControlsA = 0x1b000000,
        kCartControlsB = 0x1c000000,
        kCartExpandedA = 0x1d000000,
        kCartExpandedB = 0x1e000000,

        kInventoryGrid = 0x13000000,
        kAddToInventoryPanel = 0x16000000,
        kCartGrid = 0x19000000,
        kCareerGrid = 0x50000000,
        kAspirationGrid = 0x60000000,

        // The buttons. Those of the rewards are there twice: one of the two is shown, by whether a reward is to be had. The
        // aspiration's two are groups with a button for each aspiration.
        kInventoryButton = 0x14000000,
        kCartButton = 0x1a000000,
        kSelectNothingButton = 0x70000000,
        kUndoButton = 0x80000000,
        kRedoButton = 0x90000000,
        kCareerButton = 0xa0000000,
        kCareerButtonNoReward = 0xb0000000,
        kAspirationButtons = 0xc0000000,
        kAspirationButtonsNoReward = 0xd0000000,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnRewardsVTable();
    static const void *OwnTargetVTable();

    static cITSWinProcPanelRewards *Create(); // 0x669ce1 (__cdecl): a new one, not counted

    cTSWinProcPanelRewards();                    // 0x667b4e
    ~cTSWinProcPanelRewards() noexcept override; // 0x6681bd (deleting: 0x6683f2)
    cTSWinProcPanelRewards(const cTSWinProcPanelRewards &) = delete;
    cTSWinProcPanelRewards &operator=(const cTSWinProcPanelRewards &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x66b790
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x669a45
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x66f27d: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x66feb7: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x66fbaa
    virtual bool OnButton(ifaces::cIGZWin *window, WindowMessage *message);          // slot 25, 0x66f68f

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override;                // slot 4, 0x66bbd1: when it is shown; for the selected Sim
    void SetShown(bool shown) override;                // slot 7, 0x66e409
    void UnidentifiedPanel9(uint32_t shown) override;  // slot 9, 0x66b456: once it is shown or hidden
    void SetWantsShown(uint32_t first) override;       // slot 10, 0x66d107 (slot 3 of the rewards face too)

    // cITSWinProcPanelRewards
    void SetEnabled(bool enabled) override;                    // slot 4, 0x66d09d
    void ShowModeControls(bool first, bool askGrids) override; // slot 5, 0x66c239
    void RefreshModeControls() override;                       // slot 6, 0x668ac4

    // cIGZMessageTarget2
    bool DoMessage(void *message) override; // slot 3, 0x66964e

    bool IsEnabled() const { return mEnabled; }             // 0x66a378
    bool IsModeAvailable(uint32_t mode);                    // 0x669b39: to the selected Sim
    void UpdateUndoButtons();                               // 0x66c11e
    void SetSelectedObject(uint32_t object, bool clearGrids); // 0x66c662: 0 for none, `clearGrids` then for the grids too
    void EnableAspirationButtons(bool enabled);             // 0x66c6f0
    void ShowMode(uint32_t mode, bool refresh);             // 0x66c91f
    void SetPersonId(int16_t personId);                     // 0x66cf89
    // 0x66e8c5: in place of the inventory, what to do with the object the player holds, null when there is nothing to show.
    void ShowAddToInventory(cITSObject *object, const cIGZString *unused);

    // +0x1c: slot 10's: the controls for when the wants are shown
    bool mWantsShown = false;
    bool mEnabled = true;                                           // +0x1d
    uint32_t mMode = kInventory;                                    // +0x20
    nRZSTD::cNotificationHelp1 mNotifications;                      // +0x24: the interface's messages it listens for
    int16_t mPersonId = 0;                                          // +0x30: the selected Sim's object
    MessageIdSet mMessageIds;                                       // +0x34: and the game's
    cRZAutoRefCount<cITSWinProcRewardsCatalog> mCareerCatalog;      // +0x3c
    cRZAutoRefCount<cITSWinProcRewardsCatalog> mAspirationCatalog;  // +0x40
    cRZAutoRefCount<cITSWinProcRewardsCatalog> mInventoryGrid;      // +0x44
    cRZAutoRefCount<cITSWinProcRewardsCatalog> mCartGrid;           // +0x48
    cRZAutoRefCount<cTSWinProcAddToInventoryPanel> mAddToInventory; // +0x4c

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    void ShowChild(uint32_t child, bool shown);
    void ShowRewardButton(cITSWinProcRewardsCatalog *catalog, uint32_t button, uint32_t noRewardButton);
    void ShowAspiration(uint32_t aspiration);
    void SelectModeButton();
    void OpenGrid(uint32_t mode, bool open);
    void OnInventoryChanged(uint32_t change, int16_t objectId);
    void OfferObject(int16_t objectId, void *message);
};
static_assert(sizeof(cTSWinProcPanelRewards) == cTSWinProcPanelRewards::kSize, "size");
static_assert(offsetof(cTSWinProcPanelRewards, mWantsShown) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcPanelRewards, mEnabled) == 0x1d, "layout");
static_assert(offsetof(cTSWinProcPanelRewards, mMode) == 0x20, "layout");
static_assert(offsetof(cTSWinProcPanelRewards, mNotifications) == 0x24, "layout");
static_assert(offsetof(cTSWinProcPanelRewards, mPersonId) == 0x30, "layout");
static_assert(offsetof(cTSWinProcPanelRewards, mMessageIds) == 0x34, "layout");
static_assert(offsetof(cTSWinProcPanelRewards, mCareerCatalog) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcPanelRewards, mAspirationCatalog) == 0x40, "layout");
static_assert(offsetof(cTSWinProcPanelRewards, mInventoryGrid) == 0x44, "layout");
static_assert(offsetof(cTSWinProcPanelRewards, mCartGrid) == 0x48, "layout");
static_assert(offsetof(cTSWinProcPanelRewards, mAddToInventory) == 0x4c, "layout");

extern "C" const uint8_t cTSWinProcPanelRewards_Constructor; // 0x667b4e
extern "C" const uint8_t cTSWinProcPanelRewards_Destructor;  // 0x6681bd

extern "C" const OwnedVTable ts2_cTSWinProcPanelRewards_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelRewards_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelRewards_rewards_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelRewards_target_vftable;
inline const void *cTSWinProcPanelRewards::OwnVTable() { return &ts2_cTSWinProcPanelRewards_vftable; }
inline const void *cTSWinProcPanelRewards::OwnFaceVTable() { return &ts2_cTSWinProcPanelRewards_face_vftable; }
inline const void *cTSWinProcPanelRewards::OwnRewardsVTable() { return &ts2_cTSWinProcPanelRewards_rewards_vftable; }
inline const void *cTSWinProcPanelRewards::OwnTargetVTable() { return &ts2_cTSWinProcPanelRewards_target_vftable; }

// The game's slot RVAs (src/hook/tables/cTSWinProcPanelsRewardsWantsMotives.cpp).
struct cTSWinProcPanelRewardsAdapters {
    using Self = cTSWinProcPanelRewards;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall UnidentifiedPanel4(cITSWinProcUCPSubPanel *face);
    static void __fastcall SetShown(cITSWinProcUCPSubPanel *face, void *, bool shown);
    static void __fastcall UnidentifiedPanel9(cITSWinProcUCPSubPanel *face, void *, uint32_t shown);
    static void __fastcall SetWantsShown(cITSWinProcUCPSubPanel *face, void *, uint32_t first);
    static void __fastcall SetEnabled(cITSWinProcPanelRewards *face, void *, bool enabled);
    static void __fastcall ShowModeControls(cITSWinProcPanelRewards *face, void *, bool first, bool askGrids);
    static void __fastcall RefreshModeControls(cITSWinProcPanelRewards *face);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
