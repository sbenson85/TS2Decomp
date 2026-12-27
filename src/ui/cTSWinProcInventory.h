#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcInventoryPanelBase.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZString;
class cITSInventoryToken;
class cITSObject;
class cITSWinProcInventoryPopup;

// cTSWinProcInventory (iid 0x4f5ea653, 0x1b0 bytes; RVAs 1.18.0.187): the grid of the things in a sim's inventory. Each
// item is a token of the inventory and, once the grid has shown it, the object the token stands for. An item that was
// taken out of the grid into the world is kept aside, so that it can come back until the panel closes.
//   +0x000 cTSWinProcInventoryPanelBase (vtable 0xde6fec, 68 slots; +0x08 0xde7100, +0x0c 0xde7114, +0x160 0xde7128)
//
// A real class. The game only makes the cTSWinProcShoppingCart derived from it (0x667c4e), whose constructor and
// destructor call this class's by address.
class cTSWinProcInventory : public cTSWinProcInventoryPanelBase {
public:
    static constexpr uint32_t kIID = 0x4f5ea653;
    static constexpr uint32_t kSize = 0x1b0;
    static constexpr uint32_t kOriginalVTable = 0xde6fec;
    static constexpr uint32_t kOriginalGridVTable = 0xde7100;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde7114;
    static constexpr uint32_t kOriginalCatalogVTable = 0xde7128;

    // The commands sent to the rewards panel around the grid (cTSWinProcPanelRewards::OnCommand 0x66fbaa).
    static constexpr uint32_t kCommandInventoryEmpty = 0xef792723;
    static constexpr uint32_t kCommandItemsChanged = 0x708d9e24;
    static constexpr uint32_t kCommandItemSelected = 0x8dacdcaf; // the object's id; whether it can be used

    static constexpr uint32_t kMsgUseSelectedItem = 0xcc7ab5ae; // to cTSUserToolObject
    static constexpr uint32_t kMsgItemReturned = 0x4f73c38f;

    // The flags of an inventory's token.
    enum TokenFlag : uint16_t {
        kTokenShown = 1,  // for the player to see
        kTokenHidden = 2, // the game's own
        kTokenTaken = 4,  // out in the world; cITSInventory::PurgeMarkedTokens deletes it
    };

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCatalogVTable();

    explicit cTSWinProcInventory(cITSWinProcPanelRewards *panel); // 0x667902
    ~cTSWinProcInventory() noexcept override;                     // 0x667fe3 (deleting: 0x66834e)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x66b63d

    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 7, 0x66fdae: detached
    uint32_t GetItemCount() override { return static_cast<uint32_t>(mTokens.size()); }   // slot 25, 0x669e64
    bool PopulateCell(GridCell *cell, uint32_t index) override;                          // slot 27, 0x66e0a3
    void HideCell(GridCell *cell) override;                                              // slot 35, 0x66a30e
    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override;  // slot 39, 0x66f513
    bool OnItemSelected(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 40, 0x66ff41
    cTSWinProcGridThumbnail *CreateThumbnail() override;                                 // slot 46, 0x66955f

    virtual void SetOpen(bool open, int16_t personId); // slot 58, 0x66d723: loads or puts back the person's items
    // slot 59, 0x668502: the object goes from the world into the inventory, back to its old token if it came from here.
    virtual void ReturnObject(int16_t objectId);
    // slot 60, 0x66a81e: the item is `taken` out into the world, or not after all.
    virtual void SetItemTaken(int16_t objectId, bool taken);
    virtual void LoadItems();                                                   // slot 61, 0x66a3d7
    virtual void DeleteItemObject(cITSObject *object, cITSInventoryToken *token); // slot 62, 0x668ae3: unless in the world
    virtual void ResetItems();                                                  // slot 63, 0x66908f: what was taken is gone
    virtual void Open();                                                        // slot 64, 0x66aec2
    virtual void Close();                                                       // slot 65, 0x66ae33
    virtual void ReleaseItems();                                                // slot 66, 0x668ed5: their objects too
    virtual void ClearTakenItems();                                             // slot 67, 0x668d96

    void SelectItem(int32_t itemId) override; // cITSWinProcRewardsCatalog slot 6, 0x66ddeb

    // 0x668433: a new item, whose object may still be to load. Always answers false.
    bool AppendItem(cITSInventoryToken *token, cITSObject *object);

    using TokenList = std::vector<cRZAutoRefCount<cITSInventoryToken>>;
    using ObjectList = std::vector<cRZAutoRefCount<cITSObject>>;

    // Two parallel lists: the items taken out, and the items in the grid.
    ObjectList mTakenObjects; // +0x17c
    TokenList mTakenTokens;   // +0x188
    TokenList mTokens;        // +0x194
    ObjectList mObjects;      // +0x1a0: null until the item is shown
    cRZAutoRefCount<cITSWinProcInventoryPopup> mPopup; // +0x1ac: made with the first selection

private:
    bool LoadItem(uint32_t index);                                                      // 0x669113: true when it was new
    void GetItemText(uint32_t index, cIGZString *name, cIGZString *description) const; // 0x669e7f
    void ClearCells();                                                                  // 0x668ffa

    uint16_t MakeItemObject(cITSInventoryToken *token);
    cRZAutoRefCount<cITSInventoryToken> TakeBack(int16_t objectId, cITSObject *object);
    cRZAutoRefCount<cITSInventoryToken> StoreObject(cITSPerson *person, cITSObject *object);
    void CreatePopup();
    void ShowPopup(uint32_t index);
    void SendCommand(uint32_t command, uint32_t a = 0, uint32_t b = 0) const;
};

static_assert(sizeof(cTSWinProcInventory) == cTSWinProcInventory::kSize, "size");
static_assert(offsetof(cTSWinProcInventory, mTakenObjects) == 0x17c, "layout");
static_assert(offsetof(cTSWinProcInventory, mTakenTokens) == 0x188, "layout");
static_assert(offsetof(cTSWinProcInventory, mTokens) == 0x194, "layout");
static_assert(offsetof(cTSWinProcInventory, mObjects) == 0x1a0, "layout");
static_assert(offsetof(cTSWinProcInventory, mPopup) == 0x1ac, "layout");

extern "C" const uint8_t cTSWinProcInventory_Constructor; // 0x667902
extern "C" const uint8_t cTSWinProcInventory_Destructor;  // 0x667fe3
extern "C" const OwnedVTable ts2_cTSWinProcInventory_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventory_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventory_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventory_catalog_vftable;
inline const void *cTSWinProcInventory::OwnVTable() { return &ts2_cTSWinProcInventory_vftable; }
inline const void *cTSWinProcInventory::OwnGridVTable() { return &ts2_cTSWinProcInventory_grid_vftable; }
inline const void *cTSWinProcInventory::OwnMsgTargetVTable() { return &ts2_cTSWinProcInventory_msgtarget_vftable; }
inline const void *cTSWinProcInventory::OwnCatalogVTable() { return &ts2_cTSWinProcInventory_catalog_vftable; }

// The game's slot RVAs: `this`, or for a slot of another face that face, in ecx.
struct cTSWinProcInventoryAdapters {
    using Self = cTSWinProcInventory;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetItemCount(Self *self);
    static bool __fastcall PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index);
    static void __fastcall HideCell(Self *self, void *, Self::GridCell *cell);
    static bool __fastcall OnGridCommand(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static bool __fastcall OnItemSelected(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static cTSWinProcGridThumbnail *__fastcall CreateThumbnail(Self *self);
    static void __fastcall SetOpen(Self *self, void *, bool open, int16_t personId);
    static void __fastcall SetItemTaken(Self *self, void *, int16_t objectId, bool taken);
    static void __fastcall DeleteItemObject(Self *self, void *, cITSObject *object, cITSInventoryToken *token);
    static void __fastcall ResetItems(Self *self);
    static void __fastcall Open(Self *self);
    static void __fastcall Close(Self *self);
    static void __fastcall ReleaseItems(Self *self);
    static bool __fastcall AppendItem(Self *self, void *, cITSInventoryToken *token, cITSObject *object);
};
