#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSCatalog.h" // ProductRef
#include "ts/cTSInventoryManager.h"
#include "ui/InventoryGroups.h"
#include "ui/cTSWinProcInventoryGrid.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cITSObject;
class cITSObjectSelector;

// cTSWinProcStackableInventoryPopup (iid 0x925acbf5, 0x110 bytes; RVAs 1.18.0.187): the callout of an inventory's item
// that stands for several of its kind. It describes one like cTSWinProcInventoryPopup, and under that has a grid of them
// all to pick from.
//   +0x00 cTSWinProcPopup (vtable 0xdfd1a4, 33 slots; +0x08 0xdfd22c)
//
// A real class. Only cTSWinProcInventoryNew makes one, so nothing of the game's own tables is reached. The game's slot 28
// (0x5d7c55) only calls cTSWinProcPopup's.
class cTSWinProcStackableInventoryPopup : public cTSWinProcPopup {
public:
    static constexpr uint32_t kIID = 0x925acbf5;
    static constexpr uint32_t kSize = 0x110;
    static constexpr uint32_t kOriginalVTable = 0xdfd1a4;
    static constexpr uint32_t kOriginalPopupVTable = 0xdfd22c;

    static constexpr uint32_t kGridWindow = 0xa000; // of the callout's script, whose other windows are ObjectCallout's

    static const void *OwnVTable();
    static const void *OwnPopupVTable();

    explicit cTSWinProcStackableInventoryPopup(uint32_t scriptInstance); // 0x784d55
    ~cTSWinProcStackableInventoryPopup() noexcept override;              // 0x784df2 (deleting: 0x784f02)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x785232

    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x784f24
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x785f22: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x785fdf: detached
    uint32_t GetScriptInstance() override { return mScriptInstance; }                // slot 25, folded 0x24bda0
    void OnBeforeShow() override;                                                    // slot 26, 0x784f75: fills the window
    void OnBeforeHide() override { ForgetObject(); }                                 // slot 27, 0x784f49

    virtual cITSWinProcPopup *GetPopup() { return this; }                       // slot 30, folded 0x3a4f40
    virtual void SetStack(cTSInventoryManager *manager, InventoryGroup *stack); // slot 31, 0x785275: copies the stack
    virtual void UnidentifiedSlot32(bool value) { mUnidentified98 = value; }    // slot 32, 0x785268

    uint32_t mScriptInstance; // +0x90
    // DEVIATION(init): 0x784d55 leaves it unset; it is read only once the window is attached.
    int32_t mMinHeight = 0;       // +0x94: the script's own height
    // DEVIATION(init): 0x784d55 leaves it unset as well.
    bool mUnidentified98 = false; // +0x98: unused: set by slot 32 (0x785268), read by no code of the class
    uint32_t mUnidentified9c[4] = {}; // +0x9c: unused: only the constructor 0x784d55 touches them, with 0
    cRZAutoRefCount<cITSObjectSelector> mObjectInfo; // +0xac: of the object, while shown
    ProductRef mProduct; // +0xb0: never set, though 0x784f75 and 0x785351 would describe it
    cRZAutoRefCount<cITSObject> mObject;             // +0xb4: the one described
    cRZAutoRefCount<cTSInventoryManager> mManager;   // +0xb8
    cRZAutoRefCount<cTSWinProcInventoryGrid> mGrid;  // +0xbc
    cRZString mName;                                 // +0xc0
    cRZString mDescription;                          // +0xe0
    InventoryGroup mStack;                           // +0x100

private:
    ifaces::cIGZWin *Window() const { return static_cast<ifaces::cIGZWin *>(mWindow.mObject); }

    void ForgetObject();
    void FillGrid();                 // 0x7851bd
    void SelectItem(uint32_t index); // 0x7852ab: one of the stack
    void DescribeObject();           // 0x785351
    int32_t PlaceGrid(int32_t top) const;
};

static_assert(sizeof(cTSWinProcStackableInventoryPopup) == cTSWinProcStackableInventoryPopup::kSize, "size");
static_assert(offsetof(cTSWinProcStackableInventoryPopup, mScriptInstance) == 0x90, "layout");
static_assert(offsetof(cTSWinProcStackableInventoryPopup, mMinHeight) == 0x94, "layout");
static_assert(offsetof(cTSWinProcStackableInventoryPopup, mUnidentified98) == 0x98, "layout");
static_assert(offsetof(cTSWinProcStackableInventoryPopup, mObjectInfo) == 0xac, "layout");
static_assert(offsetof(cTSWinProcStackableInventoryPopup, mObject) == 0xb4, "layout");
static_assert(offsetof(cTSWinProcStackableInventoryPopup, mGrid) == 0xbc, "layout");
static_assert(offsetof(cTSWinProcStackableInventoryPopup, mName) == 0xc0, "layout");
static_assert(offsetof(cTSWinProcStackableInventoryPopup, mDescription) == 0xe0, "layout");
static_assert(offsetof(cTSWinProcStackableInventoryPopup, mStack) == 0x100, "layout");

extern "C" const OwnedVTable ts2_cTSWinProcStackableInventoryPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcStackableInventoryPopup_popup_vftable;
inline const void *cTSWinProcStackableInventoryPopup::OwnVTable()
{
    return &ts2_cTSWinProcStackableInventoryPopup_vftable;
}
inline const void *cTSWinProcStackableInventoryPopup::OwnPopupVTable()
{
    return &ts2_cTSWinProcStackableInventoryPopup_popup_vftable;
}
