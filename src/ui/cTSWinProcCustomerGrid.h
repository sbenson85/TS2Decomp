#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcCustomerPopup.h"
#include "ui/cTSWinProcNeighborGrid.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcCustomerGrid (0x198 bytes; RVAs 1.18.0.187): the customers of a business, with the popup that explains the
// loyalty stars while the pointer is over a customer.
//   +0x000 cTSWinProcNeighborGrid (vtables 0xdef610, +0x08 0xdef6e0, +0x0c 0xdef6f4, +0x160 0xdef708)
class cTSWinProcCustomerGrid : public cTSWinProcNeighborGrid {
public:
    static constexpr uint32_t kSize = 0x198;
    static constexpr uint32_t kOriginalVTable = 0xdef610;
    static constexpr uint32_t kOriginalGridVTable = 0xdef6e0;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdef6f4;
    static constexpr uint32_t kOriginalFilterVTable = 0xdef708;

    static constexpr uint32_t kPopupDelay = 500; // milliseconds

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFilterVTable();

    cTSWinProcCustomerGrid();                    // inlined in 0x6f3897
    ~cTSWinProcCustomerGrid() noexcept override; // 0x6f0fce (deleting: 0x6f13db)

    // cTSWinProcGrid
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6f4d7b: detached
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;            // slot 28, 0x6f1ef2
    void DestroyCell(GridCell *cell) override;                                    // slot 29, 0x6f2272

    // cIGZWinMessageFilter: slot 3, 0x6f230f: the popup comes and goes with the pointer.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override;

    void ShowPopup(ifaces::cIGZWin *window); // 0x6f3b3f: next to `window`, once the pointer has rested there
    void HidePopup();                        // 0x6f2904

    cRZAutoRefCount<cITSWinProcCustomerPopup> mPopup; // +0x190
};
static_assert(sizeof(cTSWinProcCustomerGrid) == cTSWinProcCustomerGrid::kSize, "size");
static_assert(offsetof(cTSWinProcCustomerGrid, mPopup) == 0x190, "layout");

extern "C" const uint8_t cTSWinProcCustomerGrid_Destructor; // 0x6f0fce
extern "C" const OwnedVTable ts2_cTSWinProcCustomerGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomerGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomerGrid_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCustomerGrid_filter_vftable;
inline const void *cTSWinProcCustomerGrid::OwnVTable() { return &ts2_cTSWinProcCustomerGrid_vftable; }
inline const void *cTSWinProcCustomerGrid::OwnGridVTable() { return &ts2_cTSWinProcCustomerGrid_grid_vftable; }
inline const void *cTSWinProcCustomerGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcCustomerGrid_msgtarget_vftable; }
inline const void *cTSWinProcCustomerGrid::OwnFilterVTable() { return &ts2_cTSWinProcCustomerGrid_filter_vftable; }
