#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcGrid.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSInventory;
class cITSInventoryToken;
class cITSObject;
class cITSPerson;
class cITSWinProcGiveGift;

// cITSWinProcGiveGiftCatalog (iid 0x922669d3, 17 slots): the +0x160 face, through which the dialog uses its two grids.
class cITSWinProcGiveGiftCatalog : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x922669d3;

    virtual void UpdateLayout() = 0;              // slot 3
    // slot 4: does nothing (folded 0x0300a0), as cITSWinProcRewardsCatalog's
    virtual void SetWantsShown(uint32_t) = 0;
    virtual void SetVisible(bool visible) = 0;    // slot 5
    virtual void SelectItem(int32_t index) = 0;   // slot 6: below 0 for none
    virtual bool HasAvailableItem() = 0;          // slot 7
    virtual bool IsExpanded() = 0;                // slot 8
    // Slot 9: opens the grid for a person by their object id, with what is in their inventory if `load`, or closes it.
    virtual void SetOpen(bool open, int16_t personId, bool load) = 0;
    virtual cITSInventoryToken *GetToken(int32_t index) = 0; // slot 10: not counted; null below 0
    virtual cITSInventoryToken *GetSelectedToken() = 0;      // slot 11: not counted
    virtual cITSObject *GetSelectedObject() = 0;             // slot 12: not counted
    virtual void AddItem(cITSInventoryToken *token, cITSObject *object) = 0; // slot 13: makes the object when it is null
    virtual void RemoveItem(cITSInventoryToken *token) = 0;  // slot 14
    virtual int32_t GetCount() = 0;                          // slot 15
    virtual int32_t GetTotalValue() = 0;                     // slot 16: of the items' objects
};

// cTSWinProcGiveGiftCatalog (0x18c bytes; RVAs 1.18.0.187): one of the gift dialog's two grids of inventory items: what
// the giver has, or the gifts picked from it. The dialog moves items between them; each shows as the object it stands for,
// which exists only while the grid is open.
//   +0x000 cTSWinProcGrid (the game's vtable 0xdf1144, 54 slots; +0x08 0xdf1220, +0x0c 0xdf1234)
//   +0x160 cITSWinProcGiveGiftCatalog (0xdf1248, 17 slots)
class cTSWinProcGiveGiftCatalog : public cTSWinProcGrid, public cITSWinProcGiveGiftCatalog {
public:
    static constexpr uint32_t kIID = 0x12266b44; // the class itself
    static constexpr uint32_t kSize = 0x18c;
    static constexpr uint32_t kOriginalVTable = 0xdf1144;
    static constexpr uint32_t kOriginalGridVTable = 0xdf1220;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf1234;
    static constexpr uint32_t kOriginalCatalogVTable = 0xdf1248;

    static constexpr uint32_t kThumbnailScript = 0xfeedeabe;

    using TokenList = std::vector<cRZAutoRefCount<cITSInventoryToken>>;
    using ObjectList = std::vector<cRZAutoRefCount<cITSObject>>;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCatalogVTable();

    explicit cTSWinProcGiveGiftCatalog(cITSWinProcGiveGift *dialog); // 0x6fddd3
    ~cTSWinProcGiveGiftCatalog() noexcept override;                  // 0x6fdf8f (deleting: 0x6fe08a)

    // cIGZUnknown (all four faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6ff464
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcGrid
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x700115: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x700572: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7004c4
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mTokens.size()); } // slot 25, folded 0x6fea16
    bool PopulateCell(GridCell *cell, uint32_t index) override;        // slot 27, 0x6ffafb
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override; // slot 28, 0x6fe709
    void SetCellIndex(GridCell *cell, uint32_t index) override;        // slot 30, 0x6ffa8f
    void HideCell(GridCell *cell) override;                            // slot 35, 0x6fedd6

    // The dialog's own code calls none of the next two.
    virtual void SetItemsEnabled(bool enabled) { mItemsEnabled = enabled; } // slot 46, 0x6ff592
    virtual bool IsEmpty() { return mTokens.empty(); }                      // slot 47, 0x6feefe
    virtual void LoadItems(); // slot 48, 0x6fef27: what the player can see in the person's inventory and may give away
    virtual void DeleteItemObject(cITSObject *object, cITSInventoryToken *token); // slot 49, 0x6fe1d7
    virtual cITSInventory *GetInventory(); // slot 50, 0x6fe8dd: the person's, not counted
    virtual void Reload(bool load);        // slot 51, 0x6ff33c
    virtual void Close();                  // slot 52, 0x6ff0d1
    virtual void ReleaseItems();           // slot 53, 0x6fe375: the items' objects are deleted

    // cITSWinProcGiveGiftCatalog; the first also cITSWinProcGrid's
    void UpdateLayout() override;                                              // slot 3, folded 0x66bbbb
    void SetWantsShown(uint32_t) override {}                                   // slot 4, folded 0x0300a0
    void SetVisible(bool visible) override;                                    // slot 5, folded 0x66e3d8
    void SelectItem(int32_t index) override;                                   // slot 6, 0x6ff9fe
    bool HasAvailableItem() override { return true; }                          // slot 7 (folded)
    bool IsExpanded() override { return mExpanded == 1; }                      // slot 8, folded 0x66a380
    void SetOpen(bool open, int16_t personId, bool load) override;             // slot 9, 0x6ff946
    cITSInventoryToken *GetToken(int32_t index) override;                      // slot 10, 0x6fedc1
    cITSInventoryToken *GetSelectedToken() override { return GetToken(mSelected); } // slot 11, 0x6fedb8
    cITSObject *GetSelectedObject() override;                                  // slot 12, 0x6feda7
    void AddItem(cITSInventoryToken *token, cITSObject *object) override;      // slot 13, 0x6fe0df
    void RemoveItem(cITSInventoryToken *token) override;                       // slot 14, 0x6ff512
    int32_t GetCount() override { return static_cast<int32_t>(mTokens.size()); } // slot 15 (folded)
    int32_t GetTotalValue() override;                                          // slot 16, 0x6fe990

    bool mItemsEnabled = true;     // +0x164: not read
    TokenList mTokens;             // +0x168
    ObjectList mObjects;           // +0x174: null until the item is shown
    int32_t mSelected = -1;        // +0x180: the selected item, -1 for none
    int16_t mPersonId = 0;         // +0x184: the person's object
    bool mOpen = false;            // +0x186
    cITSWinProcGiveGift *mDialog;  // +0x188: not counted; not read

private:
    cITSPerson *GetPerson() const;          // 0x6fe817: not counted
    bool LoadItem(uint32_t index);          // 0x6fe52e: makes the item's object when it has none; true when it did
    void OnItemClicked(uint32_t index, uint32_t cell); // 0x6ff367
    void ClearCells();                      // 0x6fe49a
    // (0x6fea26 is inventory_item::GetText with the item's token and object.)
};
static_assert(sizeof(cTSWinProcGiveGiftCatalog) == cTSWinProcGiveGiftCatalog::kSize, "size");
static_assert(offsetof(cTSWinProcGiveGiftCatalog, mItemsEnabled) == 0x164, "layout");
static_assert(offsetof(cTSWinProcGiveGiftCatalog, mTokens) == 0x168, "layout");
static_assert(offsetof(cTSWinProcGiveGiftCatalog, mObjects) == 0x174, "layout");
static_assert(offsetof(cTSWinProcGiveGiftCatalog, mSelected) == 0x180, "layout");
static_assert(offsetof(cTSWinProcGiveGiftCatalog, mOpen) == 0x186, "layout");
static_assert(offsetof(cTSWinProcGiveGiftCatalog, mDialog) == 0x188, "layout");

extern "C" const uint8_t cTSWinProcGiveGiftCatalog_Constructor; // 0x6fddd3
extern "C" const uint8_t cTSWinProcGiveGiftCatalog_Destructor;  // 0x6fdf8f

extern "C" const OwnedVTable ts2_cTSWinProcGiveGiftCatalog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGiveGiftCatalog_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGiveGiftCatalog_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcGiveGiftCatalog_catalog_vftable;
inline const void *cTSWinProcGiveGiftCatalog::OwnVTable() { return &ts2_cTSWinProcGiveGiftCatalog_vftable; }
inline const void *cTSWinProcGiveGiftCatalog::OwnGridVTable() { return &ts2_cTSWinProcGiveGiftCatalog_grid_vftable; }
inline const void *cTSWinProcGiveGiftCatalog::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcGiveGiftCatalog_msgtarget_vftable;
}
inline const void *cTSWinProcGiveGiftCatalog::OwnCatalogVTable() { return &ts2_cTSWinProcGiveGiftCatalog_catalog_vftable; }
