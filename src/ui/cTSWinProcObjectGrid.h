#pragma once
#include "ui/cTSWinProcGrid2.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSWinProcObjectGrid (iid 0x32375443, 0x170 bytes; RVAs 1.18.0.187): a grid of objects, or of persons, by their ids:
// what the player has put into the fridge or the juicer.
//   +0x000 cTSWinProcGrid2 (vtable 0xe01bb8, 47 slots; +0x08 0xe01c78, +0x0c 0xe01c8c)
class cTSWinProcObjectGrid : public cTSWinProcGrid2 {
public:
    static constexpr uint32_t kIID = 0x32375443;
    static constexpr uint32_t kSize = 0x170;
    static constexpr uint32_t kOriginalVTable = 0xe01bb8;
    static constexpr uint32_t kOriginalGridVTable = 0xe01c78;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe01c8c;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcObjectGrid();                    // 0x7c854f
    ~cTSWinProcObjectGrid() noexcept override; // 0x7c8590 (deleting: 0x7c85ba)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7c8619

    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 7, 0x7c875a: detached
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mItems.size()); } // slot 25, 0x7c8609
    bool PopulateCell(GridCell *cell, uint32_t index) override;                       // slot 27, 0x7c86c7
    cTSWinProcGridThumbnail *CreateThumbnail() override;                              // slot 46, folded 0x7c818e

    void AddObject(int32_t objectId, bool update); // 0x7c85dc
    // 0x7c8657: the id of the item taken off the grid, 0 when none was selected. The next one is selected, or the one before
    // it when it was the last. The parameter (always true) is not looked at: the layout is updated in any case.
    int32_t RemoveSelected(bool update);

    std::vector<int32_t> mItems; // +0x160: ids of objects, or of persons' data
    bool mShowsObjects = true;   // +0x16c: false for persons
};
static_assert(sizeof(cTSWinProcObjectGrid) == cTSWinProcObjectGrid::kSize, "size");
static_assert(offsetof(cTSWinProcObjectGrid, mItems) == 0x160, "layout");
static_assert(offsetof(cTSWinProcObjectGrid, mShowsObjects) == 0x16c, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcObjectGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcObjectGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcObjectGrid_msgtarget_vftable;
inline const void *cTSWinProcObjectGrid::OwnVTable() { return &ts2_cTSWinProcObjectGrid_vftable; }
inline const void *cTSWinProcObjectGrid::OwnGridVTable() { return &ts2_cTSWinProcObjectGrid_grid_vftable; }
inline const void *cTSWinProcObjectGrid::OwnMsgTargetVTable() { return &ts2_cTSWinProcObjectGrid_msgtarget_vftable; }
