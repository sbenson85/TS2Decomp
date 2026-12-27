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

// cTSWinProcAspirationRewardsCatalog (0x184 bytes; RVAs 1.18.0.187): the rewards panel's grid of the aspiration rewards,
// which the selected Sim buys with their aspiration points, and which shows those points and leads to the Sim's lifetime
// aspiration benefits.
//   +0x000 cTSWinProcGrid (the game's vtable 0xde6c64, 46 slots; +0x08 0xde6d20, +0x0c 0xde6d34)
//   +0x160 cITSWinProcRewardsCatalog (0xde6d48, 9 slots)
//
// A real class. Its constructor is hooked for the game's cTSWinProcPanelRewards, so nothing reaches the game's own tables.
class cTSWinProcAspirationRewardsCatalog : public cTSWinProcGrid, public cITSWinProcRewardsCatalog {
public:
    static constexpr uint32_t kSize = 0x184;
    static constexpr uint32_t kOriginalVTable = 0xde6c64;
    static constexpr uint32_t kOriginalGridVTable = 0xde6d20;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde6d34;
    static constexpr uint32_t kOriginalCatalogVTable = 0xde6d48;

    static constexpr uint32_t kMsgRewardPointsChanged = 0x8dac8cfc; // from the interface's bridge

    // The windows of the grid's script beside the grid itself. Of the last three one is shown.
    enum Control : uint32_t {
        kPointsText = 0xa1,
        kBenefitsButton = 0xe0000000,      // the selected Sim has lifetime aspiration benefits to choose
        kNoBenefitsButton = 0xe0000001,
        kBenefitsMark = 0xe0000005,
    };
    static constexpr uint32_t kThumbnailScript = 0x49064805;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCatalogVTable();

    cTSWinProcAspirationRewardsCatalog();                    // 0x667775
    ~cTSWinProcAspirationRewardsCatalog() noexcept override; // 0x667e39 (deleting: 0x6682eb)

    // cIGZUnknown (all four faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x66b59d
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcGrid
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;   // slot 3, 0x66999a
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;      // slot 6, 0x66ee83: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;      // slot 7, 0x66fd16: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;          // slot 13, 0x66f9e5
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mProducts.size()); } // slot 25, folded 0x669e54
    bool PopulateCell(GridCell *cell, uint32_t index) override;                        // slot 27, 0x66def7
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;                 // slot 28, 0x669343
    void SetCellIndex(GridCell *cell, uint32_t index) override;                        // slot 30, 0x66de1f

    // cITSWinProcRewardsCatalog; the first also cITSWinProcGrid's
    void UpdateLayout() override;                                // slot 3, 0x66b8b3
    void SetWantsShown(uint32_t) override {}                     // slot 4, folded 0x0300a0
    void SetVisible(bool visible) override;                      // slot 5, 0x66e392
    void SelectItem(int32_t index) override;                     // slot 6, 0x66dcc9
    bool HasAvailableItem() override;                            // slot 7, 0x6689ee
    bool IsExpanded() override { return mExpanded == 1; }        // slot 8 (folded)

    rewards_catalog::ProductList mProducts;                      // +0x164: once the grid has been laid out
    int32_t mSelected = -1;                                      // +0x170: the selected product, -1 for none
    nRZSTD::cNotificationHelp1 mNotifications;                   // +0x174
    rewards_catalog::DescriptionRef mDescription;                // +0x180: made with the first selection

private:
    void LoadProducts();                                         // 0x66a618
    uint32_t GetPoints() const;                                  // 0x669d24: the selected Sim's aspiration points
    bool IsAvailable(cITSProduct *product) const;                // 0x66a3a1
    void ShowItem(uint32_t index, uint32_t cell);                // 0x66afbc

    void ShowPoints();
    void ShowBenefitsButton();
    void OpenBenefits();
};
static_assert(sizeof(cTSWinProcAspirationRewardsCatalog) == cTSWinProcAspirationRewardsCatalog::kSize, "size");
static_assert(offsetof(cTSWinProcAspirationRewardsCatalog, mProducts) == 0x164, "layout");
static_assert(offsetof(cTSWinProcAspirationRewardsCatalog, mSelected) == 0x170, "layout");
static_assert(offsetof(cTSWinProcAspirationRewardsCatalog, mNotifications) == 0x174, "layout");
static_assert(offsetof(cTSWinProcAspirationRewardsCatalog, mDescription) == 0x180, "layout");

extern "C" const uint8_t cTSWinProcAspirationRewardsCatalog_Constructor; // 0x667775
extern "C" const uint8_t cTSWinProcAspirationRewardsCatalog_Destructor;  // 0x667e39

extern "C" const OwnedVTable ts2_cTSWinProcAspirationRewardsCatalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAspirationRewardsCatalog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAspirationRewardsCatalog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcAspirationRewardsCatalog_catalog_vftable;
inline const void *cTSWinProcAspirationRewardsCatalog::OwnVTable() { return &ts2_cTSWinProcAspirationRewardsCatalog_vftable; }
inline const void *cTSWinProcAspirationRewardsCatalog::OwnGridVTable()
{
    return &ts2_cTSWinProcAspirationRewardsCatalog_grid_vftable;
}
inline const void *cTSWinProcAspirationRewardsCatalog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcAspirationRewardsCatalog_msgtarget_vftable;
}
inline const void *cTSWinProcAspirationRewardsCatalog::OwnCatalogVTable()
{
    return &ts2_cTSWinProcAspirationRewardsCatalog_catalog_vftable;
}
