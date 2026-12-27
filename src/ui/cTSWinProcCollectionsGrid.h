#pragma once
#include "cas/cTSBinCatalog.h" // BinList
#include "game/owned.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>

struct cGZPersistResourceKey;

// cTSWinProcCollectionsGrid (iid 0x11658f0f, the class itself; 0x168 bytes; RVAs 1.18.0.187): the grid of the dialog in
// which the player orders the collections. It shows a list that the dialog keeps.
//   +0x000 cTSWinProcGrid (the game's vtable 0xe02f00, 46 slots; +0x08 0xe02fbc, +0x0c 0xe02fd0)
//
// A real class. Only cTSWinProcCollectionsSortDialog makes one, so nothing of the game's own tables is reached.
class cTSWinProcCollectionsGrid : public cTSWinProcGrid {
public:
    static constexpr uint32_t kIID = 0x11658f0f;
    static constexpr uint32_t kSize = 0x168;
    static constexpr uint32_t kOriginalVTable = 0xe02f00;
    static constexpr uint32_t kOriginalGridVTable = 0xe02fbc;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe02fd0;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcCollectionsGrid();                    // 0x7d9422
    ~cTSWinProcCollectionsGrid() noexcept override; // 0x7d9456 (deleting: 0x7d94a2)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7d960e
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d9740: detached
    uint32_t GetItemCount() override;                                             // slot 25, folded 0x77c12d
    bool PopulateCell(GridCell *cell, uint32_t index) override;                   // slot 27, 0x7d96bc
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override;            // slot 28, 0x7d94e5
    void ResetAndRefresh(bool rebuildLayout) override;                            // slot 38, 0x7d94c4: empties the list

    void SetCollections(nTSCASCore::BinList *collections);  // 0x7d95d0: the list stays the caller's
    bool SelectCollection(const cGZPersistResourceKey &key); // 0x7d964c: false when it isn't listed

    nTSCASCore::BinList *mCollections = nullptr; // +0x160
    bool mOwnsCollections = true;                // +0x164: false from the first SetCollections on

private:
    void DropCollections();
};
static_assert(sizeof(cTSWinProcCollectionsGrid) == cTSWinProcCollectionsGrid::kSize, "size");
static_assert(offsetof(cTSWinProcCollectionsGrid, mCollections) == 0x160, "layout");
static_assert(offsetof(cTSWinProcCollectionsGrid, mOwnsCollections) == 0x164, "layout");

extern "C" const uint8_t cTSWinProcCollectionsGrid_Constructor; // 0x7d9422
extern "C" const OwnedVTable ts2_cTSWinProcCollectionsGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollectionsGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCollectionsGrid_msgtarget_vftable;
inline const void *cTSWinProcCollectionsGrid::OwnVTable() { return &ts2_cTSWinProcCollectionsGrid_vftable; }
inline const void *cTSWinProcCollectionsGrid::OwnGridVTable() { return &ts2_cTSWinProcCollectionsGrid_grid_vftable; }
inline const void *cTSWinProcCollectionsGrid::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcCollectionsGrid_msgtarget_vftable;
}
