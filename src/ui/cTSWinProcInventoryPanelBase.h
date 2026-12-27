#pragma once
#include "rz/cNotificationHelp1.h"
#include "ui/cITSWinProcRewardsCatalog.h"
#include "ui/cTSWinProcGrid2.h"

#include <cstddef>
#include <cstdint>

class cITSInventory;
class cITSPerson;

// cTSWinProcInventoryPanelBase (0x17c bytes; RVAs 1.18.0.187): a grid of the rewards panel that shows what one sim carries.
// Abstract. The sim's inventory holds tokens; an item's object exists only while it is shown, loaded from the records the
// token names.
//   +0x000 cTSWinProcGrid2 (vtable 0xde6b28, 58 slots; +0x08 0xde6c14, +0x0c 0xde6c28)
//   +0x160 cITSWinProcRewardsCatalog (0xde6c3c, 9 slots)
//
// A real class. Its bodies are hooked to ours for the game's cTSWinProcInventoryNew and cTSWinProcShoppingCart, which
// derive from it; those of a few bytes that are folded with other classes' are ours in our tables only.
class cTSWinProcInventoryPanelBase : public cTSWinProcGrid2, public cITSWinProcRewardsCatalog {
public:
    static constexpr uint32_t kSize = 0x17c;
    static constexpr uint32_t kOriginalVTable = 0xde6b28;
    static constexpr uint32_t kOriginalGridVTable = 0xde6c14;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde6c28;
    static constexpr uint32_t kOriginalCatalogVTable = 0xde6c3c;

    // QueryInterface (0x66b6cf) answers it with the catalog too; nothing in the game asks for it.
    static constexpr uint32_t kUnidentifiedCatalogIID = 0xf24dda6b;

    static constexpr uint32_t kMsgLayoutChanged = 0x2f5d1d55; // from cTSUIBridge: lay the grid out again

    // The panel's two halves and the button in them that uses the selected item.
    static constexpr uint32_t kCollapsedControls = 0x1000;
    static constexpr uint32_t kExpandedControls = 0x2000;
    static constexpr uint32_t kUseButton = 0x100a;

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCatalogVTable();

    explicit cTSWinProcInventoryPanelBase(cITSWinProcPanelRewards *panel); // 0x667a38
    ~cTSWinProcInventoryPanelBase() noexcept override;                     // 0x6680f2 (deleting: 0x668392)

    // cIGZUnknown (all four faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x66b6cf
    uint32_t AddRef() override { return cTSWinProcGrid2::AddRef(); }
    uint32_t Release() override { return cTSWinProcGrid2::Release(); }

    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x669a0c
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x66f08e: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x66fe34: detached
    void OnSizeChanged() override;                                                   // slot 41, 0x66ff36

    virtual void SetItemsEnabled(bool enabled) { mItemsEnabled = enabled; }      // slot 47, 0x66d090
    virtual bool IsEmpty() { return GetItemCount() == 0; }                       // slot 48, 0x66a36c
    virtual int16_t GetPersonId() { return mPersonId; }                          // slot 49, 0x669646
    virtual void SetPersonId(int16_t personId) { mPersonId = personId; }         // slot 50, 0x66d714: 0 for none
    virtual cITSPerson *GetPerson();                                             // slot 51, 0x6695c3: not counted
    virtual cITSInventory *GetInventory();                                       // slot 52, 0x669d9f: the person's
    virtual bool IsItemLocked(uint32_t) { return !mItemsEnabled; }               // slot 53, 0x66a38b
    virtual bool IsItemUsable(uint32_t) { return mItemsEnabled; }                // slot 54, 0x66a398
    virtual void RecheckWants();                                                 // slot 55, 0x66b82e: of everybody here
    virtual uint16_t LoadItemObject(cITSPerson *person, uint32_t recordId);      // slot 56, 0x669307: 0 when it can't
    virtual void UpdateButtons();                                                // slot 57, 0x66e941

    // cITSWinProcGrid slot 3 (+0x08) and cITSWinProcRewardsCatalog slot 3 (+0x160), 0x66bbbb
    void UpdateLayout() override;

    // cITSWinProcRewardsCatalog (+0x160)
    void SetWantsShown(uint32_t) override {}               // slot 4, folded 0x0300a0
    void SetVisible(bool visible) override;                // slot 5, 0x66e3d8
    bool HasAvailableItem() override { return true; }      // slot 7, folded 0x144910
    bool IsExpanded() override { return mExpanded == 1; }  // slot 8, 0x66a380

    nRZSTD::cNotificationHelp1 mNotifications; // +0x164
    bool mItemsEnabled = true;                 // +0x170
    cITSWinProcPanelRewards *mPanel;           // +0x174: not counted
    bool mOpen = false;                        // +0x178: the items are loaded
    int16_t mPersonId = 0;                     // +0x17a: the sim's object

private:
    void UpdateUseButton(uint32_t controls);
};

static_assert(sizeof(cTSWinProcInventoryPanelBase) == cTSWinProcInventoryPanelBase::kSize, "size");
static_assert(offsetof(cTSWinProcInventoryPanelBase, mNotifications) == 0x164, "layout");
static_assert(offsetof(cTSWinProcInventoryPanelBase, mItemsEnabled) == 0x170, "layout");
static_assert(offsetof(cTSWinProcInventoryPanelBase, mPanel) == 0x174, "layout");
static_assert(offsetof(cTSWinProcInventoryPanelBase, mOpen) == 0x178, "layout");
static_assert(offsetof(cTSWinProcInventoryPanelBase, mPersonId) == 0x17a, "layout");

extern "C" const uint8_t cTSWinProcInventoryPanelBase_Constructor; // 0x667a38
extern "C" const uint8_t cTSWinProcInventoryPanelBase_Destructor;  // 0x6680f2
extern "C" const OwnedVTable ts2_cTSWinProcInventoryPanelBase_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventoryPanelBase_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventoryPanelBase_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcInventoryPanelBase_catalog_vftable;
inline const void *cTSWinProcInventoryPanelBase::OwnVTable() { return &ts2_cTSWinProcInventoryPanelBase_vftable; }
inline const void *cTSWinProcInventoryPanelBase::OwnGridVTable()
{
    return &ts2_cTSWinProcInventoryPanelBase_grid_vftable;
}
inline const void *cTSWinProcInventoryPanelBase::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcInventoryPanelBase_msgtarget_vftable;
}
inline const void *cTSWinProcInventoryPanelBase::OwnCatalogVTable()
{
    return &ts2_cTSWinProcInventoryPanelBase_catalog_vftable;
}

// The game's slot RVAs: `this`, or for a slot of another face that face, in ecx.
struct cTSWinProcInventoryPanelBaseAdapters {
    using Self = cTSWinProcInventoryPanelBase;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall OnSizeChanged(Self *self);
    static void __fastcall SetItemsEnabled(Self *self, void *, bool enabled);
    static bool __fastcall IsEmpty(Self *self);
    static int16_t __fastcall GetPersonId(Self *self);
    static void __fastcall SetPersonId(Self *self, void *, int16_t personId);
    static cITSPerson *__fastcall GetPerson(Self *self);
    static cITSInventory *__fastcall GetInventory(Self *self);
    static bool __fastcall IsItemLocked(Self *self, void *, uint32_t index);
    static bool __fastcall IsItemUsable(Self *self, void *, uint32_t index);
    static void __fastcall RecheckWants(Self *self);
    static uint32_t __fastcall LoadItemObject(Self *self, void *, cITSPerson *person, uint32_t recordId);
};
