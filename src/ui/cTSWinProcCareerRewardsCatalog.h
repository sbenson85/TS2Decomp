#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cNotificationHelp1.h"
#include "ts/cITSProduct.h"
#include "ui/RewardsCatalogParts.h"
#include "ui/cITSWinProcProductDescriptionPopup.h"
#include "ui/cITSWinProcRewardsCatalog.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcCareerRewardsCatalog (0x184 bytes; RVAs 1.18.0.187): the rewards panel's grid of the career rewards, of
// which the selected Sim can take those their career has unlocked.
//   +0x000 cTSWinProcGrid (the game's vtable 0xde6e28, 46 slots; +0x08 0xde6ee4, +0x0c 0xde6ef8)
//   +0x160 cITSWinProcRewardsCatalog (0xde6f0c, 9 slots)
//
// A real class. Its constructor is hooked for the game's cTSWinProcPanelRewards, so nothing reaches the game's own tables.
class cTSWinProcCareerRewardsCatalog : public cTSWinProcGrid, public cITSWinProcRewardsCatalog {
public:
    static constexpr uint32_t kSize = 0x184;
    static constexpr uint32_t kOriginalVTable = 0xde6e28;
    static constexpr uint32_t kOriginalGridVTable = 0xde6ee4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde6ef8;
    static constexpr uint32_t kOriginalCatalogVTable = 0xde6f0c;

    // Sent by the interface's bridge (cITSUIBridge::kCareerRewardsChanged); the grid is filled anew for it.
    static constexpr uint32_t kMsgCareerRewardsChanged = 0xcdb87338;
    static constexpr uint32_t kThumbnailScript = 0x49064810;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCatalogVTable();

    cTSWinProcCareerRewardsCatalog();                    // 0x667862
    ~cTSWinProcCareerRewardsCatalog() noexcept override; // 0x667f65 (deleting: 0x66832c)

    // cIGZUnknown (all four faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x66b59d
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcGrid
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;   // slot 3, 0x6699d3
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;      // slot 6, 0x66ee83: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;      // slot 7, 0x66fd16: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;          // slot 13, 0x66fb81
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mProducts.size()); } // slot 25, folded 0x669e54
    bool PopulateCell(GridCell *cell, uint32_t index) override;                        // slot 27, 0x66dfcd
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;                 // slot 28, 0x669451
    void SetCellIndex(GridCell *cell, uint32_t index) override;                        // slot 30, 0x66de8b

    // cITSWinProcRewardsCatalog; the first also cITSWinProcGrid's
    void UpdateLayout() override;                                // slot 3, 0x66bb6a
    void SetWantsShown(uint32_t) override {}                     // slot 4, folded 0x0300a0
    void SetVisible(bool visible) override;                      // slot 5, 0x66e392
    void SelectItem(int32_t index) override;                     // slot 6, 0x66dd5a
    bool HasAvailableItem() override;                            // slot 7, 0x668a39
    bool IsExpanded() override { return mExpanded == 1; }        // slot 8 (folded)

    rewards_catalog::ProductList mProducts;                      // +0x164: once the grid has been laid out
    int32_t mSelected = -1;                                      // +0x170: the selected product, -1 for none
    nRZSTD::cNotificationHelp1 mNotifications;                   // +0x174
    rewards_catalog::DescriptionRef mDescription;                // +0x180: made with the first selection

private:
    void LoadProducts();                                         // 0x66a71b
    bool IsAvailable(cITSProduct *product) const;                // 0x66a3ca
    void ShowItem(uint32_t index, uint32_t cell);                // 0x66b209
};
static_assert(sizeof(cTSWinProcCareerRewardsCatalog) == cTSWinProcCareerRewardsCatalog::kSize, "size");
static_assert(offsetof(cTSWinProcCareerRewardsCatalog, mProducts) == 0x164, "layout");
static_assert(offsetof(cTSWinProcCareerRewardsCatalog, mSelected) == 0x170, "layout");
static_assert(offsetof(cTSWinProcCareerRewardsCatalog, mNotifications) == 0x174, "layout");
static_assert(offsetof(cTSWinProcCareerRewardsCatalog, mDescription) == 0x180, "layout");

extern "C" const uint8_t cTSWinProcCareerRewardsCatalog_Constructor; // 0x667862
extern "C" const uint8_t cTSWinProcCareerRewardsCatalog_Destructor;  // 0x667f65

extern "C" const OwnedVTable ts2_cTSWinProcCareerRewardsCatalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCareerRewardsCatalog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCareerRewardsCatalog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCareerRewardsCatalog_catalog_vftable;
inline const void *cTSWinProcCareerRewardsCatalog::OwnVTable() { return &ts2_cTSWinProcCareerRewardsCatalog_vftable; }
inline const void *cTSWinProcCareerRewardsCatalog::OwnGridVTable()
{
    return &ts2_cTSWinProcCareerRewardsCatalog_grid_vftable;
}
inline const void *cTSWinProcCareerRewardsCatalog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcCareerRewardsCatalog_msgtarget_vftable;
}
inline const void *cTSWinProcCareerRewardsCatalog::OwnCatalogVTable()
{
    return &ts2_cTSWinProcCareerRewardsCatalog_catalog_vftable;
}
