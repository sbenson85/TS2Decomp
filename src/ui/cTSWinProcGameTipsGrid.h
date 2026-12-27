#pragma once
#include "ts/cTSGameTipService.h"
#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcGameTipThumbnail (iid 0x718aca58, 0x18 bytes, vtable 0xdfc4e4, 30 slots; RVAs 1.18.0.187): one game tip in the
// grid below: a button with the tip's name, cut to the button's width, with the whole name as the tooltip.
//
// A real class. Only the grid makes one (with the constructor inline), so nothing of the game's own table is reached.
class cTSWinProcGameTipThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0x718aca58;
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kOriginalVTable = 0xdfc4e4;

    static const void *OwnVTable();

    cTSWinProcGameTipThumbnail();
    ~cTSWinProcGameTipThumbnail() noexcept override; // 0x77bfdd (deleting: 0x77c03a)

    bool QueryInterface(uint32_t riid, void **ppv) override;                    // slot 0, 0x77c1d8
    uint32_t GetItemId() override { return mTip.Get() ? mTip->GetId() : 0; } // slot 25, 0x77c11e

    void SetTip(cITSGameTip *tip, bool refresh); // 0x77c305
    void Refresh();                              // 0x77c240: the button's caption and tooltip; nothing without a button

    cRZAutoRefCount<cITSGameTip> mTip; // +0x14
};

static_assert(sizeof(cTSWinProcGameTipThumbnail) == cTSWinProcGameTipThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcGameTipThumbnail, mTip) == 0x14, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcGameTipThumbnail_vftable;
inline const void *cTSWinProcGameTipThumbnail::OwnVTable() { return &ts2_cTSWinProcGameTipThumbnail_vftable; }

// cTSWinProcGameTipsGrid (iid 0xf18ac7cd, 0x164 bytes; RVAs 1.18.0.187): the list of the game tips of one category in the
// options (cTSWinProcOptionsPanelGameTips). An item's id is its tip's. The first tip is selected when none is.
//   +0x000 cTSWinProcGrid2 (vtable 0xdfc3fc, 47 slots; +0x08 0xdfc4bc, +0x0c 0xdfc4d0)
//
// A real class. Only the options panel makes one: the constructor and the two members that the panel calls are hooked,
// the rest is reached through our tables.
class cTSWinProcGameTipsGrid : public cTSWinProcGrid2 {
public:
    static constexpr uint32_t kIID = 0xf18ac7cd;
    static constexpr uint32_t kSize = 0x164;
    static constexpr uint32_t kOriginalVTable = 0xdfc3fc;
    static constexpr uint32_t kOriginalGridVTable = 0xdfc4bc;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdfc4d0;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    explicit cTSWinProcGameTipsGrid(ifaces::cIGZWinGen *window); // 0x77bf7a: attached to `window` when it is given
    ~cTSWinProcGameTipsGrid() noexcept override;                 // 0x77c021 (deleting: 0x77c059)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x77c202
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, folded 0x77c3c5: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, folded 0x77c3da: detached
    uint32_t GetItemCount() override;                                             // slot 25, folded 0x77c12d
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x77c342
    uint32_t GetItemIndex(uint32_t itemId) override;                              // slot 31, 0x77c0dd: -1 for none
    bool IsValidItemId(uint32_t itemId) override;                                 // slot 32, 0x77c07b
    cTSWinProcGridThumbnail *CreateThumbnail() override;                          // slot 46, 0x77c08d
    void UpdateLayout() override;                                                 // +8 slot 3, 0x77c2c0

    // 0x77c326: the tips to show; the list stays the caller's.
    void SetTips(GameTipList *tips, bool update);
    cITSGameTip *GetSelectedTip(); // 0x77c143: null for none; not counted for the caller

    GameTipList *mTips = nullptr; // +0x160
};

static_assert(sizeof(cTSWinProcGameTipsGrid) == cTSWinProcGameTipsGrid::kSize, "size");
static_assert(offsetof(cTSWinProcGameTipsGrid, mTips) == 0x160, "layout");

extern "C" const uint8_t cTSWinProcGameTipsGrid_Constructor; // 0x77bf7a
extern "C" const OwnedVTable ts2_cTSWinProcGameTipsGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGameTipsGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGameTipsGrid_msgtarget_vftable;
inline const void *cTSWinProcGameTipsGrid::OwnVTable() { return &ts2_cTSWinProcGameTipsGrid_vftable; }
inline const void *cTSWinProcGameTipsGrid::OwnGridVTable() { return &ts2_cTSWinProcGameTipsGrid_grid_vftable; }
inline const void *cTSWinProcGameTipsGrid::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcGameTipsGrid_msgtarget_vftable;
}
