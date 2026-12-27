#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSInventoryManager.h"
#include "ui/InventoryGroups.h"
#include "ui/cTSWinProcInventoryPanelBase.h"

#include <cstddef>
#include <cstdint>

class cITSObject;
class cITSWinProcInventoryPopup;
class cTSWinProcStackableInventoryPopup;

// cTSWinProcInventoryNew (iid 0xd25193b6, 0x198 bytes; RVAs 1.18.0.187): the rewards panel's grid of what a sim carries.
// Things of one kind share a cell, which shows how many there are.
//   +0x000 cTSWinProcInventoryPanelBase (vtable 0xde73bc, 59 slots; +0x08 0xde74ac, +0x0c 0xde74c0, +0x160 0xde74d4)
//
// A real class. Its constructor is hooked, so the game's cTSWinProcPanelRewards, the only maker, makes ours; SetOpen and
// PutObject are hooked for that class's calls.
class cTSWinProcInventoryNew : public cTSWinProcInventoryPanelBase {
public:
    static constexpr uint32_t kIID = 0xd25193b6;
    static constexpr uint32_t kSize = 0x198;
    static constexpr uint32_t kOriginalVTable = 0xde73bc;
    static constexpr uint32_t kOriginalGridVTable = 0xde74ac;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde74c0;
    static constexpr uint32_t kOriginalCatalogVTable = 0xde74d4;

    static constexpr uint32_t kUseButtonExpanded = 0x200a; // kUseButton of the expanded half

    static constexpr uint32_t kMsgFirstItem = 0xac76f625; // an item came back into the empty grid

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCatalogVTable();

    explicit cTSWinProcInventoryNew(cITSWinProcPanelRewards *panel); // 0x66799a
    ~cTSWinProcInventoryNew() noexcept override;                     // 0x668074 (deleting: 0x668370)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x66b686

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 6, 0x66f02a: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 7, 0x66fe0c: detached
    uint32_t GetItemCount() override { return mGroups.GetCount(); }                      // slot 25, 0x669e74
    bool PopulateCell(GridCell *cell, uint32_t index) override;                          // slot 27, 0x66e1d3
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override;  // slot 39, 0x66f5ca
    bool OnItemSelected(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 40, 0x670201
    cTSWinProcGridThumbnail *CreateThumbnail() override;                                 // slot 46, 0x669591
    void UpdateButtons() override;                                                       // slot 57, 0x66ea35

    // slot 58, 0x66ab33: the item is `taken` out into the world, or not after all.
    virtual void SetItemTaken(int16_t objectId, bool taken);

    void SelectItem(int32_t itemId) override; // cITSWinProcRewardsCatalog slot 6, folded 0x66ddeb

    void SetOpen(bool open, int16_t personId); // 0x66d76a: loads or puts back the person's items
    // 0x6688b7: the object goes from the world into the inventory, back to its old token if it came from here.
    void PutObject(int16_t objectId);

    InventoryGroups mGroups;                                        // +0x17c: the items
    cRZAutoRefCount<cTSInventoryManager> mManager;                  // +0x18c
    cRZAutoRefCount<cITSWinProcInventoryPopup> mPopup;              // +0x190: made with the first selection
    cRZAutoRefCount<cTSWinProcStackableInventoryPopup> mStackPopup; // +0x194: likewise; for more than one of a kind

private:
    void Open();                           // 0x66af2e
    void Close();                          // 0x66ae68
    void LoadItems();                      // 0x66a4d7
    void ResetItems();                     // 0x6690d5
    void AddToken(int16_t token);          // 0x6684ee
    cITSObject *LoadObject(int16_t token); // 0x6692f4: null without a manager
    void UpdateUseButton(uint32_t controls, uint32_t button);

    void ShowCount(ifaces::cIGZWin *cell, int32_t count);
    void CreatePopups();
    void ShowPopup(uint32_t index, cITSObject *object);
    void ShowSingle(ifaces::cIGZWin *cell, cITSObject *object);
    void ShowStack(ifaces::cIGZWin *cell, InventoryGroup &stack);
    void ShowSelection(uint32_t index);
    void AnnounceSelected(uint32_t index, cITSObject *object);
    void SendCommand(uint32_t command, uint32_t a = 0, uint32_t b = 0) const;
};

static_assert(sizeof(cTSWinProcInventoryNew) == cTSWinProcInventoryNew::kSize, "size");
static_assert(offsetof(cTSWinProcInventoryNew, mGroups) == 0x17c, "layout");
static_assert(offsetof(cTSWinProcInventoryNew, mManager) == 0x18c, "layout");
static_assert(offsetof(cTSWinProcInventoryNew, mPopup) == 0x190, "layout");
static_assert(offsetof(cTSWinProcInventoryNew, mStackPopup) == 0x194, "layout");

extern "C" const uint8_t cTSWinProcInventoryNew_Constructor; // 0x66799a
extern "C" const OwnedVTable ts2_cTSWinProcInventoryNew_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventoryNew_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventoryNew_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventoryNew_catalog_vftable;
inline const void *cTSWinProcInventoryNew::OwnVTable() { return &ts2_cTSWinProcInventoryNew_vftable; }
inline const void *cTSWinProcInventoryNew::OwnGridVTable() { return &ts2_cTSWinProcInventoryNew_grid_vftable; }
inline const void *cTSWinProcInventoryNew::OwnMsgTargetVTable() { return &ts2_cTSWinProcInventoryNew_msgtarget_vftable; }
inline const void *cTSWinProcInventoryNew::OwnCatalogVTable() { return &ts2_cTSWinProcInventoryNew_catalog_vftable; }
