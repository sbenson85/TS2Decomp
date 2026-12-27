#pragma once
#include "ui/cTSWinProcGrid.h"

class cTSWinProcGridThumbnail;

// cTSWinProcGrid2 (0x160 bytes; RVAs 1.18.0.187): a grid whose cells are thumbnails that CreateThumbnail makes, each
// with a window of its own from the grid's thumbnail script. Abstract.
//   +0x00 cTSWinProcGrid (vtable 0xddfb34, 47 slots; +0x08 0xddfbf4, +0x0c 0xddfc08)
//
// A real class. The constructor and CreateCell are hooked to ours; the destructors are cTSWinProcGrid's (0x74668e,
// deleting 0x601ed7), folded with this class's.
class cTSWinProcGrid2 : public cTSWinProcGrid {
public:
    static constexpr uint32_t kOriginalVTable = 0xddfb34;
    static constexpr uint32_t kOriginalGridVTable = 0xddfbf4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xddfc08;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcGrid2(); // 0x601ba5
    ~cTSWinProcGrid2() noexcept override;

    // slot 28, 0x746c48: a new thumbnail in the cell. False, with the cell as it was, when the script does not load.
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;

    virtual cTSWinProcGridThumbnail *CreateThumbnail() = 0; // slot 46: new, not counted yet
};

static_assert(sizeof(cTSWinProcGrid2) == cTSWinProcGrid::kSize, "size");

extern "C" const uint8_t cTSWinProcGrid2_Constructor; // 0x601ba5
extern "C" const OwnedVTable ts2_cTSWinProcGrid2_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGrid2_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGrid2_msgtarget_vftable;
inline const void *cTSWinProcGrid2::OwnVTable() { return &ts2_cTSWinProcGrid2_vftable; }
inline const void *cTSWinProcGrid2::OwnGridVTable() { return &ts2_cTSWinProcGrid2_grid_vftable; }
inline const void *cTSWinProcGrid2::OwnMsgTargetVTable() { return &ts2_cTSWinProcGrid2_msgtarget_vftable; }

struct cTSWinProcGrid2Adapters {
    using Self = cTSWinProcGrid2;
    static bool __fastcall CreateCell(Self *self, void *, ifaces::cIGZWin *parent, Self::GridCell *cell);
};
