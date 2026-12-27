#pragma once
#include "ui/cTSWinProcInventory.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSWinProcShoppingCart (iid 0x5089e376, 0x1c0 bytes; RVAs 1.18.0.187): the rewards panel's grid of what a sim has put
// into the shopping cart. The things are in the lot's inventory, as tokens that name the sim; their use button takes them
// out again, which can be undone while the grid is open.
//   +0x000 cTSWinProcInventory (vtable 0xde7240, 74 slots; +0x08 0xde736c, +0x0c 0xde7380, +0x160 0xde7394)
//
// Unrelated to cITSShoppingCart (src/ui/cITSShoppingCart.h), the cart of clothes and catalogue products.
//
// A real class. Its constructor is hooked, so the game's cTSWinProcPanelRewards, the only maker, makes ours.
class cTSWinProcShoppingCart : public cTSWinProcInventory {
public:
    static constexpr uint32_t kIID = 0x5089e376;
    static constexpr uint32_t kSize = 0x1c0;
    static constexpr uint32_t kOriginalVTable = 0xde7240;
    static constexpr uint32_t kOriginalGridVTable = 0xde736c;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde7380;
    static constexpr uint32_t kOriginalCatalogVTable = 0xde7394;

    static constexpr uint16_t kTokenInCart = 8; // a flag of the lot's token: its first property is the sim's row

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCatalogVTable();

    explicit cTSWinProcShoppingCart(cITSWinProcPanelRewards *panel); // 0x667c4e
    ~cTSWinProcShoppingCart() noexcept override;                     // 0x668279 (deleting: 0x668411)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x66b7e5

    bool OnGridCommand(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 39, 0x66f911
    cITSInventory *GetInventory() override;                                             // slot 52, 0x669dfb: the lot's
    bool IsItemLocked(uint32_t) override { return false; }                              // slot 53, folded 0x18a7a0
    bool IsItemUsable(uint32_t) override { return false; }                              // slot 54, folded 0x18a7a0
    void RecheckWants() override {}                                                     // slot 55, folded 0x140fe0
    uint16_t LoadItemObject(cITSPerson *person, uint32_t recordId) override;            // slot 56, 0x669325
    void UpdateButtons() override;                                                      // slot 57, 0x66eb27
    void ReturnObject(int16_t) override {}                                              // slot 59, folded 0x0300a0
    void LoadItems() override;                                                          // slot 61, 0x66a5e7
    void DeleteItemObject(cITSObject *object, cITSInventoryToken *token) override;      // slot 62, 0x668c84
    void ResetItems() override;                                                         // slot 63, 0x6690f3
    void Open() override;                                                               // slot 64, 0x66af97
    void Close() override;                                                              // slot 65, 0x66ae93
    void ClearTakenItems() override; // slot 67, 0x668db0: with their objects, which are nowhere in the world

    virtual bool IsCartEmpty(int16_t personId); // slot 68, 0x66a2f7: the sim's
    virtual void Undo();                        // slot 69, 0x66a2a6: puts the item last taken out back
    virtual void Redo();                        // slot 70, 0x66a259
    virtual bool CanUndo();                     // slot 71, 0x668aa7
    virtual bool CanRedo();                     // slot 72, 0x668a84
    // slot 73, 0x66c4ad: adds the sim's items to the grid. With `onlyLook` it adds none and answers whether there are any.
    virtual bool LoadPersonItems(int16_t personId, bool onlyLook);

    int32_t mHistoryPosition = -1; // +0x1b0: of the next one to redo; -1 while nothing is undone
    std::vector<int32_t> mHistory; // +0x1b4: the ids of the objects taken out

private:
    cITSObject *GetSelectedObject(); // 0x66a23b
    void UpdateTakeButton(uint32_t controls);
    void ClearHistory();
};

static_assert(sizeof(cTSWinProcShoppingCart) == cTSWinProcShoppingCart::kSize, "size");
static_assert(offsetof(cTSWinProcShoppingCart, mHistoryPosition) == 0x1b0, "layout");
static_assert(offsetof(cTSWinProcShoppingCart, mHistory) == 0x1b4, "layout");

extern "C" const uint8_t cTSWinProcShoppingCart_Constructor; // 0x667c4e
extern "C" const OwnedVTable ts2_cTSWinProcShoppingCart_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcShoppingCart_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcShoppingCart_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcShoppingCart_catalog_vftable;
inline const void *cTSWinProcShoppingCart::OwnVTable() { return &ts2_cTSWinProcShoppingCart_vftable; }
inline const void *cTSWinProcShoppingCart::OwnGridVTable() { return &ts2_cTSWinProcShoppingCart_grid_vftable; }
inline const void *cTSWinProcShoppingCart::OwnMsgTargetVTable() { return &ts2_cTSWinProcShoppingCart_msgtarget_vftable; }
inline const void *cTSWinProcShoppingCart::OwnCatalogVTable() { return &ts2_cTSWinProcShoppingCart_catalog_vftable; }
