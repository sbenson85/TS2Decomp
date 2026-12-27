#pragma once
#include "ts/cTSInventoryManager.h"
#include "ui/cTSWinProcGrid2.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSInventory;
class cITSInventoryTokenFilter;
class cITSPerson;

// cTSWinProcInventoryGrid (iid 0x7238806f, 0x174 bytes; RVAs 1.18.0.187): a grid of the objects of some tokens of an
// inventory: a fridge's, a juicer's or a sim's food, or the items of one stack (cTSWinProcStackableInventoryPopup).
//   +0x000 cTSWinProcGrid2 (vtable 0xe01acc, 47 slots; +0x08 0xe01b8c, +0x0c 0xe01ba0)
//
// A real class. The constructor is hooked, so the game's dialogs make ours; they call the other members hooked here.
class cTSWinProcInventoryGrid : public cTSWinProcGrid2 {
public:
    static constexpr uint32_t kIID = 0x7238806f;
    static constexpr uint32_t kSize = 0x174;
    static constexpr uint32_t kOriginalVTable = 0xe01acc;
    static constexpr uint32_t kOriginalGridVTable = 0xe01b8c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xe01ba0;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();

    explicit cTSWinProcInventoryGrid(bool resetAtDetach); // 0x7c7fe6
    ~cTSWinProcInventoryGrid() noexcept override;         // 0x7c8082 (deleting: 0x7c80e8)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7c8224

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;      // slot 6, 0x7c849c: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;      // slot 7, 0x7c8500: detached
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mTokens.size()); } // slot 25, 0x7c81c0
    bool PopulateCell(GridCell *cell, uint32_t index) override;                        // slot 27, 0x7c83b6
    void ResetAndRefresh(bool rebuildLayout) override;                                 // slot 38, 0x7c8175: no items
    cTSWinProcGridThumbnail *CreateThumbnail() override;                               // slot 46, folded 0x7c818e

    void SetManager(cTSInventoryManager *manager) { mManager = manager; } // 0x7c83ab (eax-ignored: the old one's Release)

    // The tokens of the inventory that `filter` accepts, or all of them for null.
    void LoadInventory(cITSInventory *inventory, cITSInventoryTokenFilter *filter, bool update); // 0x7c82da
    void LoadPerson(cITSPerson *person, cITSInventoryTokenFilter *filter, bool update);          // 0x7c8380

    void AddToken(int16_t token, bool update);     // 0x7c812f
    void AddObject(int16_t objectId, bool update); // 0x7c810a: puts the object into the inventory
    // 0x7c8262: from the grid only. When it was the last one, the one before it is selected. `update` (always true) is not
    // looked at: the layout is updated in any case.
    void RemoveSelected(bool update);

    int32_t GetSelectedObjectId(); // 0x7c81cf: 0 for none
    int16_t GetSelectedToken();    // 0x7c8207: -1 for none

    cRZAutoRefCount<cTSInventoryManager> mManager; // +0x160
    std::vector<int16_t> mTokens;                  // +0x164: the items
    bool mResetAtDetach;                           // +0x170: the manager
    bool mPicturesDrawnAnew = true;                // +0x171
};

static_assert(sizeof(cTSWinProcInventoryGrid) == cTSWinProcInventoryGrid::kSize, "size");
static_assert(offsetof(cTSWinProcInventoryGrid, mManager) == 0x160, "layout");
static_assert(offsetof(cTSWinProcInventoryGrid, mTokens) == 0x164, "layout");
static_assert(offsetof(cTSWinProcInventoryGrid, mResetAtDetach) == 0x170, "layout");
static_assert(offsetof(cTSWinProcInventoryGrid, mPicturesDrawnAnew) == 0x171, "layout");

extern "C" const uint8_t cTSWinProcInventoryGrid_Constructor; // 0x7c7fe6
extern "C" const OwnedVTable ts2_cTSWinProcInventoryGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventoryGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventoryGrid_msgtarget_vftable;
inline const void *cTSWinProcInventoryGrid::OwnVTable() { return &ts2_cTSWinProcInventoryGrid_vftable; }
inline const void *cTSWinProcInventoryGrid::OwnGridVTable() { return &ts2_cTSWinProcInventoryGrid_grid_vftable; }
inline const void *cTSWinProcInventoryGrid::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcInventoryGrid_msgtarget_vftable;
}

struct cTSWinProcInventoryGridAdapters {
    using Self = cTSWinProcInventoryGrid;
    static void __fastcall RemoveSelected(Self *self, void *, bool update);
};
