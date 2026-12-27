#pragma once
#include "game/owned.h"
#include "rz/cRZStopwatch.h"
#include "ts/cTSBusinessInfo.h" // BusinessPersonIdVector
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>

class cIGZWinGen;
class cTSWinProcSimThumbnail;

// cTSWinProcNeighborGrid (0x190 bytes; RVAs 1.18.0.187): a grid of neighbours in the windows of a Sim's own business. A
// double click on one who is on the lot moves the camera to them; a right click makes it follow them.
//   +0x000 cTSWinProcGrid (vtables 0xdef504, 51 slots; +0x08 0xdef5d4; +0x0c 0xdef5e8)
//   +0x160 cIGZWinMessageFilter (0xdef5fc, 4 slots): for the thumbnails; it lets every message pass
//
// Standalone shape: only objects of the derived classes exist, and ours alone build them (cTSWinProcManageBusiness).
class cTSWinProcNeighborGrid : public cTSWinProcGrid, public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x190;
    static constexpr uint32_t kOriginalVTable = 0xdef504;
    static constexpr uint32_t kOriginalGridVTable = 0xdef5d4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdef5e8;
    static constexpr uint32_t kOriginalFilterVTable = 0xdef5fc;

    static constexpr uint32_t kDoubleClickTime = 250; // milliseconds

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnFilterVTable();

    cTSWinProcNeighborGrid();                    // 0x6f0ec7
    ~cTSWinProcNeighborGrid() noexcept override; // 0x6f1265 (deleting: 0x6f14a1)

    bool QueryInterface(uint32_t riid, void **ppv) override { return cTSWinProcGrid::QueryInterface(riid, ppv); }
    uint32_t AddRef() override { return cTSWinProcGrid::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6f4eb0: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6f4c7d
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mNeighborIds.size()); } // slot 25, folded 0x5d7794
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x6f3496

    // slot 46, 0x6f2b7c: makes the grid the window's procedure; the thumbnails get their windows from a UI script.
    // False without a window.
    virtual bool AttachGrid(cIGZWinGen *window, int32_t lotNumber, uint32_t thumbnailScript);
    virtual void SetNeighbors(const BusinessPersonIdVector &neighborIds); // slot 47, 0x6f3df1: the page stays if they are the same
    // slot 48, 0x6f200a: loads the thumbnail's window into the cell.
    virtual bool LoadThumbnail(ifaces::cIGZWin *parent, GridCell *cell, cTSWinProcSimThumbnail *thumbnail);
    virtual void OnNeighborClick(const WindowMessage *message);  // slot 49, 0x6f2d1f: a cTSWinProcSimThumbnail's command
    virtual void OnNeighborClickR(const WindowMessage *message); // slot 50, 0x6f2d6f

    // cIGZWinMessageFilter
    bool FilterMessage(ifaces::cIGZWin *, WindowMessage *) override { return false; } // slot 3, folded 0x1474b0

    bool IsEmpty() const { return mNeighborIds.empty(); } // 0x6f2bb8: nobody to show

    // DEVIATION(init): 0x6f0ec7 leaves it unset; AttachGrid writes it before anything reads it.
    int32_t mLotNumber = 0;            // +0x164
    uint32_t mThumbnailScript = 0;     // +0x168
    BusinessPersonIdVector mNeighborIds; // +0x16c
    // +0x178: started by a click. Its alignment, the game's, rounds the derived grids' size up to 0x198.
    alignas(8) cRZStopwatch mSinceClick;

protected:
    static cTSWinProcSimThumbnail *ThumbnailOf(const GridCell &cell);
};
static_assert(sizeof(cTSWinProcNeighborGrid) == cTSWinProcNeighborGrid::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborGrid, mLotNumber) == 0x164, "layout");
static_assert(offsetof(cTSWinProcNeighborGrid, mNeighborIds) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcNeighborGrid, mSinceClick) == 0x178, "layout");

extern "C" const uint8_t cTSWinProcNeighborGrid_Constructor; // 0x6f0ec7
extern "C" const uint8_t cTSWinProcNeighborGrid_Destructor;  // 0x6f1265
extern "C" const OwnedVTable ts2_cTSWinProcNeighborGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborGrid_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborGrid_filter_vftable;
inline const void *cTSWinProcNeighborGrid::OwnVTable() { return &ts2_cTSWinProcNeighborGrid_vftable; }
inline const void *cTSWinProcNeighborGrid::OwnGridVTable() { return &ts2_cTSWinProcNeighborGrid_grid_vftable; }
inline const void *cTSWinProcNeighborGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcNeighborGrid_msgtarget_vftable; }
inline const void *cTSWinProcNeighborGrid::OwnFilterVTable() { return &ts2_cTSWinProcNeighborGrid_filter_vftable; }
