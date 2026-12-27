#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cITSProduct.h"
#include "ui/cTSWinProcGrid2.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSWinProcProductGrid (iid 0xf1678627, the class itself; 0x164 bytes; RVAs 1.18.0.187): the grid of the dialog in which
// the player orders the products of a collection. It shows a list that the dialog keeps.
//   +0x000 cTSWinProcGrid2 (the game's vtable 0xe02d64, 47 slots; +0x08 0xe02e24, +0x0c 0xe02e38)
//
// A real class. Only cTSWinProcProductSortDialog makes one, so nothing of the game's own tables is reached.
class cTSWinProcProductGrid : public cTSWinProcGrid2 {
public:
    using Products = std::vector<cRZAutoRefCount<cITSProduct>>;

    static constexpr uint32_t kIID = 0xf1678627;
    static constexpr uint32_t kSize = 0x164;
    static constexpr uint32_t kOriginalVTable = 0xe02d64;
    static constexpr uint32_t kOriginalGridVTable = 0xe02e24;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe02e38;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcProductGrid();                    // 0x7d8c50
    ~cTSWinProcProductGrid() noexcept override; // 0x7d8c9e (deleting: 0x7d8cb7)

    bool QueryInterface(uint32_t riid, void **ppv) override;                       // slot 0, 0x7d8d10
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;  // slot 7, folded 0x77c3da: detached
    uint32_t GetItemCount() override;                                              // slot 25, folded 0x77c12d
    bool PopulateCell(GridCell *cell, uint32_t index) override;                    // slot 27, 0x7d8d5b
    void ResetAndRefresh(bool rebuildLayout) override;                             // slot 38, 0x7d8cd9
    cTSWinProcGridThumbnail *CreateThumbnail() override;                           // slot 46, 0x7d8cde

    void SetProducts(const Products *products) { mProducts = products; } // folded 0x7d8d4e: the list stays the caller's

    const Products *mProducts = nullptr; // +0x160
};
static_assert(sizeof(cTSWinProcProductGrid) == cTSWinProcProductGrid::kSize, "size");
static_assert(offsetof(cTSWinProcProductGrid, mProducts) == 0x160, "layout");

extern "C" const uint8_t cTSWinProcProductGrid_Constructor; // 0x7d8c50
extern "C" const OwnedVTable ts2_cTSWinProcProductGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcProductGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcProductGrid_msgtarget_vftable;
inline const void *cTSWinProcProductGrid::OwnVTable() { return &ts2_cTSWinProcProductGrid_vftable; }
inline const void *cTSWinProcProductGrid::OwnGridVTable() { return &ts2_cTSWinProcProductGrid_grid_vftable; }
inline const void *cTSWinProcProductGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcProductGrid_msgtarget_vftable; }
